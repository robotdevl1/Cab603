// Light levels along a Scud course (see light_bake.h). A bounding volume
// tree over the pack's triangles; rays from a probe near the road under each
// recorded camera place: a fixed fan over the sky, a few toward the sun.
#include "light_bake.h"
#include "dome.h"
#include "core/video/scene.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <thread>

namespace m3 {

namespace {

// cos / sin of the fans' angles the same on every system (the C library's float
// cos and sin differ by an ulp between glibc and Android's bionic, so ARM64 phones
// made packs a few bytes apart; TECHNICAL 17 "Scud's packs on the phone"): reduced
// to [-pi, pi] and a Taylor series in double (no FMA: -ffp-contract=off), rounded once
float det_sincos(float a, bool want_sin) {
    constexpr double TWO_PI = 6.283185307179586;
    double x = double(a);
    x -= TWO_PI * std::floor(x / TWO_PI + 0.5);
    const double x2 = x * x;
    double term = want_sin ? x : 1.0, sum = term;
    for (int n = want_sin ? 2 : 1; n < 16; n++) {
        term *= -x2 / double(want_sin ? (2 * n - 1) * (2 * n - 2) : (2 * n) * (2 * n - 1));
        sum += term;
    }
    return float(sum);
}
float det_cos(float a) { return det_sincos(a, false); }
float det_sin(float a) { return det_sincos(a, true); }

struct Box {
    float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
    void add(const float* p) { for (int k = 0; k < 3; k++) { lo[k] = std::min(lo[k], p[k]); hi[k] = std::max(hi[k], p[k]); } }
    void add(const Box& b) { add(b.lo); add(b.hi); }
};
struct Node { Box box; uint32_t first = 0, count = 0, right = 0; };   // count 0: inner (left is the next node, right the other)

struct Tree {
    std::vector<float> tri;          // 9 floats a triangle, in leaf order
    std::vector<uint8_t> lit;
    std::vector<Node> nodes;

    void build(const std::vector<float>& in, const std::vector<uint8_t>& in_lit) {
        const uint32_t n = uint32_t(in_lit.size());
        std::vector<uint32_t> ids(n);
        std::vector<float> cen(size_t(n) * 3);
        for (uint32_t i = 0; i < n; i++) {
            ids[i] = i;
            for (int k = 0; k < 3; k++) cen[size_t(i) * 3 + k] = (in[size_t(i) * 9 + k] + in[size_t(i) * 9 + 3 + k] + in[size_t(i) * 9 + 6 + k]) / 3.0f;
        }
        nodes.reserve(size_t(n) / 2 + 1);
        split(in, cen, ids, 0, n);
        tri.resize(size_t(n) * 9);
        lit.resize(n);
        for (uint32_t i = 0; i < n; i++) {
            std::copy(&in[size_t(ids[i]) * 9], &in[size_t(ids[i]) * 9] + 9, &tri[size_t(i) * 9]);
            lit[i] = in_lit[ids[i]];
        }
    }
    uint32_t split(const std::vector<float>& in, const std::vector<float>& cen, std::vector<uint32_t>& ids, uint32_t a, uint32_t b) {
        const uint32_t me = uint32_t(nodes.size());
        nodes.emplace_back();
        Box box, cb;
        for (uint32_t i = a; i < b; i++) {
            for (int v = 0; v < 3; v++) box.add(&in[size_t(ids[i]) * 9 + v * 3]);
            cb.add(&cen[size_t(ids[i]) * 3]);
        }
        nodes[me].box = box;
        // the same tree on every system: nth_element's order is the library's own
        // (libstdc++ and Android's libc++ differ), so ties go by the triangle's
        // number and a leaf's triangles are sorted (else a ray meeting two at the
        // same distance took another one on the phone: TECHNICAL 17 "Scud's packs on the phone")
        if (b - a <= 4) { std::sort(ids.begin() + a, ids.begin() + b); nodes[me].first = a; nodes[me].count = b - a; return me; }
        int axis = 0;
        for (int k = 1; k < 3; k++) if (cb.hi[k] - cb.lo[k] > cb.hi[axis] - cb.lo[axis]) axis = k;
        const uint32_t mid = (a + b) / 2;
        std::nth_element(ids.begin() + a, ids.begin() + mid, ids.begin() + b,
                         [&](uint32_t x, uint32_t y) {
                             const float cx = cen[size_t(x) * 3 + axis], cy = cen[size_t(y) * 3 + axis];
                             return cx < cy || (cx == cy && x < y);
                         });
        split(in, cen, ids, a, mid);
        const uint32_t r = split(in, cen, ids, mid, b);
        nodes[me].right = r;
        return me;
    }

    static bool slab(const Box& b, const float o[3], const float inv[3], float tmax) {
        float t0 = 0, t1 = tmax;
        for (int k = 0; k < 3; k++) {
            float ta = (b.lo[k] - o[k]) * inv[k], tb = (b.hi[k] - o[k]) * inv[k];
            if (ta > tb) std::swap(ta, tb);
            t0 = std::max(t0, ta); t1 = std::min(t1, tb);
            if (t0 > t1) return false;
        }
        return true;
    }
    // the nearest hit within tmax (Moller-Trumbore, both sides): its triangle or -1
    int64_t hit(const float o[3], const float d[3], float& tmax) const {
        if (nodes.empty()) return -1;
        float inv[3];
        for (int k = 0; k < 3; k++) inv[k] = 1.0f / (std::fabs(d[k]) > 1e-12f ? d[k] : (d[k] < 0 ? -1e-12f : 1e-12f));
        uint32_t stack[64];
        int sp = 0;
        stack[sp++] = 0;
        int64_t best = -1;
        while (sp) {
            const Node& nd = nodes[stack[--sp]];
            if (!slab(nd.box, o, inv, tmax)) continue;
            if (nd.count) {
                for (uint32_t i = nd.first; i < nd.first + nd.count; i++) {
                    const float* t = &tri[size_t(i) * 9];
                    const float e1[3] = {t[3] - t[0], t[4] - t[1], t[5] - t[2]}, e2[3] = {t[6] - t[0], t[7] - t[1], t[8] - t[2]};
                    const float p[3] = {d[1] * e2[2] - d[2] * e2[1], d[2] * e2[0] - d[0] * e2[2], d[0] * e2[1] - d[1] * e2[0]};
                    const float det = e1[0] * p[0] + e1[1] * p[1] + e1[2] * p[2];
                    if (std::fabs(det) < 1e-12f) continue;
                    const float id = 1.0f / det;
                    const float s[3] = {o[0] - t[0], o[1] - t[1], o[2] - t[2]};
                    const float u = (s[0] * p[0] + s[1] * p[1] + s[2] * p[2]) * id;
                    if (u < 0 || u > 1) continue;
                    const float q[3] = {s[1] * e1[2] - s[2] * e1[1], s[2] * e1[0] - s[0] * e1[2], s[0] * e1[1] - s[1] * e1[0]};
                    const float v = (d[0] * q[0] + d[1] * q[1] + d[2] * q[2]) * id;
                    if (v < 0 || u + v > 1) continue;
                    const float tt = (e2[0] * q[0] + e2[1] * q[1] + e2[2] * q[2]) * id;
                    if (tt > 1e-3f && tt < tmax) { tmax = tt; best = i; }
                }
            } else if (sp < 62) {
                stack[sp++] = nd.right;
                stack[sp++] = uint32_t(&nd - nodes.data()) + 1;
            }
        }
        return best;
    }
};

// the scenery's own light (lighting 2b, TECHNICAL 5d "Baked light on the
// scenery"): every polygon of each still instance, at each of its vertices,
// a little off its front side: a cosine-weighted fan about the face normal
// (sky seen; a self-lit polygon met counts as light) and a few rays toward
// the pack's average sun (sun seen). The fan is fixed per normal, so
// vertices shared by polygons of one plane get the same values (no seams).
void bake_scenery(const DomePack& pack, const Tree& tree, float up, bool self_lit_is_sky,
                  std::vector<uint8_t>& vlight, std::vector<uint32_t>& vfirst) {
    const size_t ni = pack.sections.size();
    // the polygons, walked one instance at a time (the walk is not threaded)
    std::vector<float> polys, one;
    vfirst.assign(ni + 1, 0);
    for (size_t i = 0; i < ni; i++) {
        vfirst[i] = uint32_t(polys.size() / 16);
        const uint32_t node = pack.sections[i];
        if (i < pack.moving.size() && pack.moving[i]) continue;
        if ((node >= SCUD_BACKDROP_LO && node < SCUD_BACKDROP_HI) || (node >= SCUD_SEA_LO && node < SCUD_SEA_HI)) continue;
        pack_polys(pack, i, one);
        polys.insert(polys.end(), one.begin(), one.end());
    }
    const size_t np = polys.size() / 16;
    vfirst[ni] = uint32_t(np);
    vlight.assign(np * 8, 255);
    // the sun: the samples' average direction toward it
    float sun[3] = {0, 0, 0};
    const size_t n = pack.samples();
    for (size_t s = 0; s < n && pack.lights.size() == n * DomePack::LIGHT; s++)
        for (int k = 0; k < 3; k++) sun[k] += pack.lights[s * DomePack::LIGHT + k];
    const float sl = std::sqrt(sun[0] * sun[0] + sun[1] * sun[1] + sun[2] * sun[2]);
    const bool have_sun = sl > 0;
    if (have_sun) for (float& x : sun) x /= sl;
    float sb[3], se[3];
    {
        const float a[3] = {std::fabs(sun[0]) < 0.9f ? 1.0f : 0.0f, std::fabs(sun[0]) < 0.9f ? 0.0f : 1.0f, 0};
        sb[0] = sun[1] * a[2] - sun[2] * a[1]; sb[1] = sun[2] * a[0] - sun[0] * a[2]; sb[2] = sun[0] * a[1] - sun[1] * a[0];
        const float bl = std::max(1e-6f, std::sqrt(sb[0] * sb[0] + sb[1] * sb[1] + sb[2] * sb[2]));
        for (float& x : sb) x /= bl;
        se[0] = sun[1] * sb[2] - sun[2] * sb[1]; se[1] = sun[2] * sb[0] - sun[0] * sb[2]; se[2] = sun[0] * sb[1] - sun[1] * sb[0];
    }
    static const int SKY = getenv("M3_BAKE_SKY") ? std::max(1, atoi(getenv("M3_BAKE_SKY"))) : 16;   // debug: rays a vertex
    constexpr int SUN = 4;
    constexpr float SKY_FAR = 300.0f, SUN_FAR = 500.0f, OFF = 0.05f;
    std::vector<float> fan(size_t(SKY) * 3);   // about +z
    for (int i = 0; i < SKY; i++) {
        const float r = std::sqrt((i + 0.5f) / SKY), a = i * 2.39996323f;
        fan[i * 3] = r * det_cos(a); fan[i * 3 + 1] = r * det_sin(a); fan[i * 3 + 2] = std::sqrt(std::max(0.0f, 1.0f - r * r));
    }
    (void)up;
    std::atomic<size_t> next{0};
    std::atomic<uint64_t> rays{0};
    auto work = [&] {
        uint64_t my_rays = 0;
        constexpr size_t CHUNK = 256;
        for (size_t c0; (c0 = next.fetch_add(CHUNK)) < np;)
            for (size_t p = c0; p < std::min(np, c0 + CHUNK); p++) {
                const float* q = &polys[p * 16];
                const float* nn = q + 12;
                const int nv = int(q[15]);
                if (nn[0] == 0 && nn[1] == 0 && nn[2] == 0) continue;   // no normal: left lit
                // a frame about the normal
                const float a[3] = {std::fabs(nn[0]) < 0.9f ? 1.0f : 0.0f, std::fabs(nn[0]) < 0.9f ? 0.0f : 1.0f, 0};
                float b[3] = {nn[1] * a[2] - nn[2] * a[1], nn[2] * a[0] - nn[0] * a[2], nn[0] * a[1] - nn[1] * a[0]};
                const float bl = std::sqrt(b[0] * b[0] + b[1] * b[1] + b[2] * b[2]);
                for (float& x : b) x /= bl;
                const float e[3] = {nn[1] * b[2] - nn[2] * b[1], nn[2] * b[0] - nn[0] * b[2], nn[0] * b[1] - nn[1] * b[0]};
                const float facing = sun[0] * nn[0] + sun[1] * nn[1] + sun[2] * nn[2];
                for (int v = 0; v < nv && v < 4; v++) {
                    const float o[3] = {q[v * 3] + nn[0] * OFF, q[v * 3 + 1] + nn[1] * OFF, q[v * 3 + 2] + nn[2] * OFF};
                    int sky = 0;
                    for (int i = 0; i < SKY; i++) {
                        const float* f = &fan[size_t(i) * 3];
                        const float d[3] = {f[0] * b[0] + f[1] * e[0] + f[2] * nn[0], f[0] * b[1] + f[1] * e[1] + f[2] * nn[1], f[0] * b[2] + f[1] * e[2] + f[2] * nn[2]};
                        float tm = SKY_FAR;
                        const int64_t h = tree.hit(o, d, tm);
                        if (h < 0 || (self_lit_is_sky && tree.lit[size_t(h)])) sky++;
                    }
                    my_rays += SKY;
                    int seen = SUN;
                    if (have_sun && facing > 0.0f) {   // facing away: the shading has no sun there anyway
                        seen = 0;
                        for (int i = 0; i < SUN; i++) {
                            const float r = i ? 0.035f : 0.0f, an = i * 2.0943951f;
                            float d[3];
                            for (int k = 0; k < 3; k++) d[k] = sun[k] + r * (det_cos(an) * sb[k] + det_sin(an) * se[k]);
                            float tm = SUN_FAR;
                            if (tree.hit(o, d, tm) < 0) seen++;
                        }
                        my_rays += SUN;
                    }
                    uint8_t* out = &vlight[(p * 4 + size_t(v)) * 2];
                    out[0] = uint8_t(std::lround(255.0f * float(seen) / SUN));
                    out[1] = uint8_t(std::lround(255.0f * float(sky) / SKY));
                }
            }
        rays += my_rays;
    };
    const auto t0 = std::chrono::steady_clock::now();
    const unsigned nt = std::max(1u, std::min(32u, std::thread::hardware_concurrency()));
    std::vector<std::thread> threads;
    for (unsigned i = 0; i < nt; i++) threads.emplace_back(work);
    for (auto& th : threads) th.join();
    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    if (getenv("M3_PRINT_BAKE")) {   // debug: the scenery bake's size, speed and its vertices' sun / sky seen, in tenths
        int hs[11] = {}, hu[11] = {};
        for (size_t p = 0; p < np; p++)
            for (int v = 0; v < int(polys[p * 16 + 15]) && v < 4; v++) {
                hu[vlight[(p * 4 + v) * 2] * 10 / 255]++;
                hs[vlight[(p * 4 + v) * 2 + 1] * 10 / 255]++;
            }
        fprintf(stderr, "bake: scenery %zu instances, %zu polygons, %.1f M rays in %.1f s (%.2f M/s), sun (%.2f %.2f %.2f)\nbake: vertex sky tenths", ni, np,
                rays / 1e6, secs, rays / 1e6 / std::max(1e-6, secs), sun[0], sun[1], sun[2]);
        for (int i = 0; i <= 10; i++) fprintf(stderr, " %d", hs[i]);
        fprintf(stderr, "; sun tenths");
        for (int i = 0; i <= 10; i++) fprintf(stderr, " %d", hu[i]);
        fprintf(stderr, "\n");
    }
}

} // namespace

double bake_probes(const DomePack& pack, std::vector<float>& probes, bool self_lit_is_sky,
                   std::vector<uint8_t>* vlight, std::vector<uint32_t>* vfirst) {
    if (vlight) vlight->clear();
    if (vfirst) vfirst->clear();
    const auto t0 = std::chrono::steady_clock::now();
    std::vector<float> tri;
    std::vector<uint8_t> lit;
    pack_triangles(pack, tri, lit);
    Tree tree;
    tree.build(tri, lit);
    tri.clear(); tri.shrink_to_fit();
    const size_t n = pack.samples();
    // which way is up: the side the sun is on (it is above the horizon)
    double sy = 0;
    for (size_t s = 0; s < n && pack.lights.size() == n * DomePack::LIGHT; s++) sy += pack.lights[s * DomePack::LIGHT + 1];
    float up = sy < 0 ? -1.0f : 1.0f;
    if (const char* u = getenv("M3_BAKE_UP")) up = float(atof(u));   // debug: which way is up
    // the fan over the sky: cosine-weighted directions (a Fibonacci spiral)
    constexpr int SKY = 64, SUN = 8;
    constexpr float SKY_FAR = 600.0f, SUN_FAR = 500.0f, DOWN = 30.0f, LIFT = 1.0f;
    float fan[SKY][3];
    for (int i = 0; i < SKY; i++) {
        const float r = std::sqrt((i + 0.5f) / SKY), a = i * 2.39996323f;
        fan[i][0] = r * det_cos(a); fan[i][2] = r * det_sin(a); fan[i][1] = up * std::sqrt(std::max(0.0f, 1.0f - r * r));
    }
    // per sample LANES probes across the road (the recorded run keeps to one
    // line; the road is up to ~40 units wide): the run's own place and 6 and
    // 12 units to each side, square to its way; a side one that a wall
    // separates from the middle is not used (sun and sky -1)
    constexpr int L = DomePack::LANES;
    static const float side_at[L] = {-12, -6, 0, 6, 12};
    std::vector<float> raw(n * L * DomePack::PROBE, -1.0f);
    std::atomic<size_t> next{0};
    auto work = [&] {
        const float down[3] = {0, -up, 0};
        for (size_t s; (s = next.fetch_add(1)) < n;) {
            const float* c = &pack.cams[s * 3];
            const float* ca = &pack.cams[(s ? s - 1 : s) * 3];
            const float* cb = &pack.cams[(s + 1 < n ? s + 1 : s) * 3];
            float sx = -(cb[2] - ca[2]), sz = cb[0] - ca[0];
            const float sl = std::sqrt(sx * sx + sz * sz);
            if (sl > 1e-4f) { sx /= sl; sz /= sl; } else { sx = sz = 0; }
            // the road under the camera; the probe a car's height over it
            float mid[3] = {c[0], c[1], c[2]};
            {
                float t = DOWN;
                if (tree.hit(c, down, t) >= 0) mid[1] = c[1] - up * (t - LIFT);
            }
            for (int lane = 0; lane < L; lane++) {
                float* out = &raw[(s * L + lane) * DomePack::PROBE];
                float o[3] = {mid[0] + sx * side_at[lane], mid[1], mid[2] + sz * side_at[lane]};
                out[0] = o[0]; out[1] = o[1]; out[2] = o[2];
                if (side_at[lane] != 0.0f) {
                    if (sl <= 1e-4f) continue;
                    // across from the middle at a car's height: a wall between, not used
                    float d[3] = {o[0] - mid[0], 0, o[2] - mid[2]};
                    float tw = std::fabs(side_at[lane]);
                    for (float& v : d) v /= tw;
                    if (tree.hit(mid, d, tw) >= 0) continue;
                    // the road there: from a little above, down
                    const float from[3] = {o[0], o[1] + up * 3.0f, o[2]};
                    float t = DOWN;
                    if (tree.hit(from, down, t) >= 0) o[1] = from[1] - up * (t - LIFT);
                    else continue;   // nothing under it: off the course
                    if (std::fabs(o[1] - mid[1]) > 4.0f) continue;   // a wall's top, a ditch
                    out[1] = o[1];
                }
                int sky = 0;
                for (int i = 0; i < SKY; i++) {
                    float tm = SKY_FAR;
                    const int64_t h = tree.hit(o, fan[i], tm);
                    if (h < 0 || (self_lit_is_sky && tree.lit[size_t(h)])) sky++;
                }
                int sun = SUN;
                if (pack.lights.size() == n * DomePack::LIGHT) {
                    const float* l = &pack.lights[s * DomePack::LIGHT];
                    float d[3] = {l[0], l[1], l[2]};
                    const float len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
                    if (len > 0) {
                        sun = 0;
                        for (int k = 0; k < 3; k++) d[k] /= len;
                        // a narrow cone (about 2 degrees) for soft edges: two axes square to the sun
                        float a[3] = {std::fabs(d[0]) < 0.9f ? 1.0f : 0.0f, std::fabs(d[0]) < 0.9f ? 0.0f : 1.0f, 0};
                        float b[3] = {d[1] * a[2] - d[2] * a[1], d[2] * a[0] - d[0] * a[2], d[0] * a[1] - d[1] * a[0]};
                        const float bl = std::sqrt(b[0] * b[0] + b[1] * b[1] + b[2] * b[2]);
                        for (int k = 0; k < 3; k++) b[k] /= bl;
                        const float e[3] = {d[1] * b[2] - d[2] * b[1], d[2] * b[0] - d[0] * b[2], d[0] * b[1] - d[1] * b[0]};
                        for (int i = 0; i < SUN; i++) {
                            const float r = i ? 0.035f : 0.0f, an = i * 0.8975979f;
                            float dir[3];
                            for (int k = 0; k < 3; k++) dir[k] = d[k] + r * (det_cos(an) * b[k] + det_sin(an) * e[k]);
                            float tm = SUN_FAR;
                            if (tree.hit(o, dir, tm) < 0) sun++;
                        }
                    }
                }
                out[3] = float(sun) / SUN;
                out[4] = float(sky) / SKY;
            }
        }
    };
    const unsigned nt = std::max(1u, std::min(32u, std::thread::hardware_concurrency()));
    std::vector<std::thread> threads;
    for (unsigned i = 0; i < nt; i++) threads.emplace_back(work);
    for (auto& th : threads) th.join();
    // smoothed along the run (+-4 samples of the same lane, those near each
    // other only) so a car going into a tunnel darkens over a few lengths
    probes = raw;
    for (size_t s = 0; s < n; s++)
        for (int lane = 0; lane < L; lane++) {
            const float* p = &raw[(s * L + lane) * DomePack::PROBE];
            if (p[4] < 0) continue;
            float sum[2] = {0, 0}, w = 0;
            for (int64_t j = int64_t(s) - 4; j <= int64_t(s) + 4; j++) {
                if (j < 0 || j >= int64_t(n)) continue;
                const float* q = &raw[(size_t(j) * L + lane) * DomePack::PROBE];
                const float dx = q[0] - p[0], dy = q[1] - p[1], dz = q[2] - p[2];
                if (q[4] < 0 || dx * dx + dy * dy + dz * dz > 100.0f) continue;
                sum[0] += q[3]; sum[1] += q[4]; w += 1;
            }
            probes[(s * L + lane) * DomePack::PROBE + 3] = sum[0] / w;
            probes[(s * L + lane) * DomePack::PROBE + 4] = sum[1] / w;
        }
    const double probe_secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    if (vlight && vfirst) bake_scenery(pack, tree, up, self_lit_is_sky, *vlight, *vfirst);
    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    if (getenv("M3_PRINT_BAKE")) fprintf(stderr, "bake: probes %.1f s, scenery %.1f s\n", probe_secs, secs - probe_secs);
    if (getenv("M3_PRINT_BAKE")) {   // debug: the bake's size and its probes' sky and sun seen, in tenths
        int hs[11] = {}, hu[11] = {}, unused = 0;
        for (size_t k = 0; k < n * L; k++) {
            const float* q = &probes[k * DomePack::PROBE];
            if (q[4] < 0) { unused++; continue; }
            hs[int(q[4] * 10)]++; hu[int(q[3] * 10)]++;
        }
        fprintf(stderr, "\nbake: %zu triangles, %zu samples x %d probes (%d not used), up %+.0f, %u threads, %.1f s\nbake: sky tenths", tree.lit.size(), n, L, unused, up, nt, secs);
        for (int i = 0; i <= 10; i++) fprintf(stderr, " %d", hs[i]);
        fprintf(stderr, "; sun tenths");
        for (int i = 0; i <= 10; i++) fprintf(stderr, " %d", hu[i]);
        fprintf(stderr, "\n");
    }
    return secs;
}

// (moved from the core's scene.cpp, core split step 3c: they walk the pack's
// nodes with the core's walk_node)
void pack_polys(const DomePack& pack, size_t i, std::vector<float>& polys) {
    polys.clear();
    Scene s;
    walk_node(pack.mem, pack.sections[i], &pack.mats[i * 12], s, &polys);
}

void pack_flames(const DomePack& pack, std::vector<float>& out) {
    out.clear();
    auto flame = [](uint32_t n) { return (n >= 0x34C3E && n < 0x34D75) || (n >= 0x35008 && n < 0x3512B); };
    Scene s;
    for (size_t i = 0; i < pack.sections.size(); i++) {
        if (!flame(pack.sections[i])) continue;
        walk_node(pack.mem, pack.sections[i], &pack.mats[i * 12], s);
        float c[3] = {0, 0, 0};
        size_t n = 0;
        for (const auto* v : {&s.opaque, &s.alpha})
            for (const SceneVertex& x : *v) { for (int j = 0; j < 3; j++) c[j] += x.pos[j]; n++; }
        if (!n) continue;
        for (float& x : c) x /= float(n);
        // the braziers between the columns on the left where the temple begins: no light of their own (the maintainer, 2026-12-26; TECHNICAL
        // "Flame light"). The same nodes burn in the start hall, which keeps its lights, so by place
        if (pack.sections[i] >= 0x35008 && c[0] < -350.0f && c[1] > 84.0f && c[1] < 88.0f) continue;
        bool seen = false;   // one light a place (a flame steps through its nodes where it stands)
        for (size_t k = 0; k < out.size() && !seen; k += 3)
            seen = (out[k] - c[0]) * (out[k] - c[0]) + (out[k + 1] - c[1]) * (out[k + 1] - c[1]) + (out[k + 2] - c[2]) * (out[k + 2] - c[2]) < 4.0f;
        if (!seen) out.insert(out.end(), c, c + 3);
    }
    if (getenv("M3_PRINT_FLAMES")) {   // debug: the flames found
        fprintf(stderr, "flames: %zu places\n", out.size() / 3);
        for (size_t k = 0; k < out.size(); k += 3) fprintf(stderr, "  flame %.1f %.1f %.1f\n", out[k], out[k + 1], out[k + 2]);
    }
}

void pack_triangles(const DomePack& pack, std::vector<float>& tri, std::vector<uint8_t>& self_lit) {
    tri.clear(); self_lit.clear();
    Scene s;
    size_t moving = 0, far = 0, opaque = 0, alpha = 0;
    for (size_t i = 0; i < pack.sections.size(); i++) {
        const uint32_t node = pack.sections[i];
        if (i < pack.moving.size() && pack.moving[i]) { moving++; continue; }
        if ((node >= SCUD_BACKDROP_LO && node < SCUD_BACKDROP_HI) || (node >= SCUD_SEA_LO && node < SCUD_SEA_HI)) { far++; continue; }   // the far backdrop (the sky round the course), the sea
        walk_node(pack.mem, node, &pack.mats[i * 12], s);   // both sides of every polygon block light
        auto take = [&](const std::vector<SceneVertex>& v, bool cutouts_only) {
            for (size_t k = 0; k + 2 < v.size(); k += 3) {
                if (cutouts_only && !(v[k].flags & 8)) continue;   // see-through: only cut-out (contour) polygons block
                for (int j = 0; j < 3; j++) tri.insert(tri.end(), v[k + j].pos, v[k + j].pos + 3);
                self_lit.push_back((v[k].flags & (1u << 28)) ? 0 : 1);
            }
        };
        take(s.opaque, false);
        take(s.alpha, true);
        opaque += s.opaque.size() / 3; alpha += s.alpha.size() / 3;
    }
    if (getenv("M3_PRINT_BAKE"))   // debug: what the bake sees
        fprintf(stderr, "bake: %zu instances (%zu moving, %zu backdrop / sea left out), %zu opaque + %zu see-through triangles walked, %zu kept\n",
                pack.sections.size(), moving, far, opaque, alpha, self_lit.size());
}

} // namespace m3
