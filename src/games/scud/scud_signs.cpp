// Scud Race's roadside signs (scud_signs.h; TECHNICAL 15 "The roadside signs").
#include "scud_signs.h"
#include "core/board/model3.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace m3::signs {
namespace {

// Scud's program ROM: a course's record (0x80 bytes each) points at +0x10 to
// its list of things that stand by the road, 0x20 bytes each: a number and
// the yaw, the pitch, x, y, z, the routine that runs it and that routine's
// own word; the list ends with the number -1. A loose sign's word points to
// what kind it is.
constexpr uint32_t BASE = 0xFF800000, RECORDS = 0xFFF50D0C, SIGN_ROUTINE = 0x39488;
constexpr uint32_t MAX_THINGS = 400, MAX_POINTS = 16;
// Scud's object numbers and their models (culling nodes)
constexpr std::pair<uint32_t, uint32_t> MODELS[] = {
    {0x005, 0x300e6}, {0x006, 0x30104}, {0x00b, 0x31e96}, {0x024, 0x329d6}, {0x1bf, 0x349a0}, {0x1c0, 0x349d2}, {0x1c1, 0x349f0}};

constexpr float RATE = 57.5f;             // board frames a second
constexpr int SUB = 4;                    // physics steps a frame
constexpr float DT = 1.0f / RATE / SUB;
constexpr float GRAVITY = 9.8f;           // a unit is a metre; Scud's own fall for them
constexpr float CAR_SIDE = 1.0f, CAR_LOW = -0.3f, CAR_HIGH = 1.3f, CAR_LONG = 2.3f;   // a car's box about its place on the road
constexpr float REACH = 8.0f;             // a car further off is not looked at
constexpr float LIFT = 0.4f;              // a car's nose slopes: it throws a sign up a little
constexpr float SPIN_MOST = 20.0f;        // radians a second (Scud's own reach 50: a blur)
constexpr float GRIP = 0.8f;              // friction on the road at least: at rest 40-120 units on, as most of Scud's
constexpr float QUIET = 20;               // frames between two sounds of one sign
constexpr uint32_t CAR = 0x501080, CAR_STRIDE = 0x1000, CARS = 40;   // Daytona's car blocks
constexpr uint32_t MODE = 0x105005;       // 0x0f-0x11 the race, 0x12 on: after the player's finish, 0x15 on: the staff roll, a replay

uint32_t u32(const std::vector<uint8_t>& c, uint32_t a) {
    const uint32_t o = a - BASE;
    if (o > c.size() || c.size() - o < 4) return 0;
    return uint32_t(c[o]) << 24 | uint32_t(c[o + 1]) << 16 | uint32_t(c[o + 2]) << 8 | c[o + 3];
}
float f32(const std::vector<uint8_t>& c, uint32_t a) { const uint32_t v = u32(c, a); float f; std::memcpy(&f, &v, 4); return f; }
float busf(const Model3& b, uint32_t a) {
    if (a + 4 > b.ram.size()) return 0;
    const uint8_t* p = &b.ram[a];
    const uint32_t v = uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
    float f; std::memcpy(&f, &v, 4); return f;
}
float dot(const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
void cross(const float* a, const float* b, float* o) {
    const float x = a[1] * b[2] - a[2] * b[1], y = a[2] * b[0] - a[0] * b[2], z = a[0] * b[1] - a[1] * b[0];
    o[0] = x; o[1] = y; o[2] = z;
}
void turned(const Body& s, const float* l, float* o) {   // a local direction in world
    for (int j = 0; j < 3; j++) o[j] = l[0] * s.rot[j] + l[1] * s.rot[3 + j] + l[2] * s.rot[6 + j];
}
void inv_inertia(const Body& s, const Kind& k, const float* v, float* o) {
    float l[3];
    for (int i = 0; i < 3; i++) l[i] = dot(&s.rot[i * 3], v) / k.inertia[i];
    turned(s, l, o);
}
float resist(const Body& s, const Kind& k, const float* r, const float* n) {   // how hard it is to push along n at r
    float a[3], b[3], c[3];
    cross(r, n, a); inv_inertia(s, k, a, b); cross(b, r, c);
    return 1.0f + dot(n, c);
}
// a contact at r from the centre of mass, normal n (out of the other body),
// the other moving at `other` and not pushed back; false: already parting
bool contact(Body& s, const Kind& k, const float* r, const float* n, const float* other, float bounce, float friction) {
    float v[3];
    cross(s.spin, r, v);
    for (int i = 0; i < 3; i++) v[i] += s.vel[i] - other[i];
    const float vn = dot(v, n);
    if (vn >= 0) return false;
    const float jn = -(1 + (vn < -0.5f ? bounce : 0)) * vn / resist(s, k, r, n);
    float j[3], t[3];
    for (int i = 0; i < 3; i++) { j[i] = n[i] * jn; t[i] = v[i] - n[i] * vn; }
    const float ts = std::sqrt(dot(t, t));
    if (ts > 1e-4f) {
        for (float& x : t) x /= ts;
        const float jt = std::fmin(ts / resist(s, k, r, t), friction * jn);
        for (int i = 0; i < 3; i++) j[i] -= t[i] * jt;
    }
    float m[3], w[3];
    cross(r, j, m); inv_inertia(s, k, m, w);
    for (int i = 0; i < 3; i++) { s.vel[i] += j[i]; s.spin[i] += w[i]; }
    return true;
}
void turn(Body& s, float h) {
    for (int row = 0; row < 3; row++) {
        float d[3];
        cross(s.spin, &s.rot[row * 3], d);
        for (int i = 0; i < 3; i++) s.rot[row * 3 + i] += d[i] * h;
    }
    float *x = s.rot, *y = s.rot + 3, *z = s.rot + 6;   // kept a rotation
    float l = std::sqrt(dot(y, y)); for (int i = 0; i < 3; i++) y[i] /= l;
    cross(y, z, x); l = std::sqrt(dot(x, x)); for (int i = 0; i < 3; i++) x[i] /= l;
    cross(x, y, z);
}
// the road under a place: the highest polygon there not over it by more than
// a unit (Scud's MEDIUM passes over itself); a point of it and its normal
bool ground(const Layout& l, const float* at, float* p, float* n) {
    bool found = false;
    float best = 0;
    for (const Quad& q : l.ground) {
        int left = 0, right = 0;
        for (int i = 0; i < 4; i++) {
            const int j = (i + 1) & 3;
            const float c = (q.x[j] - q.x[i]) * (at[2] - q.z[i]) - (q.z[j] - q.z[i]) * (at[0] - q.x[i]);
            left += c > 0; right += c < 0;
        }
        if (left && right) continue;
        const float a[3] = {q.x[1] - q.x[0], q.y[1] - q.y[0], q.z[1] - q.z[0]}, b[3] = {q.x[3] - q.x[0], q.y[3] - q.y[0], q.z[3] - q.z[0]};
        float m[3];
        cross(a, b, m);
        const float len = std::sqrt(dot(m, m));
        if (!(len > 1e-6f) || std::fabs(m[1]) < 0.2f * len) continue;
        for (float& x : m) x /= m[1] < 0 ? -len : len;
        const float y = q.y[0] - (m[0] * (at[0] - q.x[0]) + m[2] * (at[2] - q.z[0])) / m[1];
        if (y > at[1] + 1.0f || (found && y <= best)) continue;
        found = true; best = y;
        p[0] = at[0]; p[1] = y; p[2] = at[2];
        std::memcpy(n, m, sizeof m);
    }
    return found;
}
// one car against one sign: pushed at the middle of what touches; true: pushed
bool hit(Body& s, const Kind& k, const Car& c, const float* car_at) {
    float r[3] = {};
    int count = 0;
    for (const auto& l : k.touch) {
        float p[3], d[3];
        turned(s, l.data(), p);
        for (int i = 0; i < 3; i++) d[i] = s.at[i] + p[i] - car_at[i];
        const float up = dot(d, c.up);
        if (std::fabs(dot(d, c.side)) > CAR_SIDE || up < CAR_LOW || up > CAR_HIGH || std::fabs(dot(d, c.ahead)) > CAR_LONG) continue;
        for (int i = 0; i < 3; i++) r[i] += p[i];
        count++;
    }
    if (!count) return false;
    for (float& x : r) x /= float(count);
    float d[3], n[3];
    for (int i = 0; i < 3; i++) d[i] = s.at[i] - car_at[i];
    const float side = dot(d, c.side), ahead = dot(d, c.ahead);
    if (std::fabs(side) / CAR_SIDE > std::fabs(ahead) / CAR_LONG && std::fabs(side) > CAR_SIDE)
        for (int i = 0; i < 3; i++) n[i] = side < 0 ? -c.side[i] : c.side[i];
    else {
        for (int i = 0; i < 3; i++) n[i] = (ahead < 0 ? -c.ahead[i] : c.ahead[i]) + LIFT * c.up[i];
        const float len = std::sqrt(dot(n, n));
        for (float& x : n) x /= len;
    }
    return contact(s, k, r, n, c.vel, k.bounce, k.friction);
}
} // namespace

Layout read(const std::vector<uint8_t>& scud, int course, uint32_t quads, uint32_t quad_count) {
    Layout out;
    std::vector<uint32_t> known;   // out.kinds' addresses
    uint32_t a = u32(scud, RECORDS + 0x80 * uint32_t(course) + 0x10);
    for (uint32_t i = 0; i < MAX_THINGS && a >= BASE && u32(scud, a) != 0xFFFFFFFF; i++, a += 0x20) {
        if (u32(scud, a + 0x14) != SIGN_ROUTINE) continue;
        const uint32_t k = u32(scud, a + 0x18);
        size_t kind = size_t(std::find(known.begin(), known.end(), k) - known.begin());
        if (kind == known.size()) {
            Kind d;
            for (auto& [object, node] : MODELS) if (object == u32(scud, k)) d.node = node;
            d.sound = u32(scud, k + 8);
            for (int j = 0; j < 3; j++) { d.inertia[j] = f32(scud, k + 0x14 + 4 * j); d.middle[j] = f32(scud, k + 0x28 + 4 * j); }
            d.bounce = f32(scud, k + 0x20);
            d.friction = f32(scud, k + 0x24);
            const uint32_t n = u32(scud, k + 0x34);
            if (!d.node || n < 3 || n > MAX_POINTS || !(d.inertia[0] > 0 && d.inertia[1] > 0 && d.inertia[2] > 0)) continue;
            for (uint32_t p = 0; p < n; p++)
                d.points.push_back({f32(scud, k + 0x38 + 12 * p), f32(scud, k + 0x3C + 12 * p), f32(scud, k + 0x40 + 12 * p)});
            d.touch = d.points;
            for (uint32_t p = 0; p < n; p++)
                for (uint32_t q = p + 1; q < n; q++)
                    for (float t : {0.25f, 0.5f, 0.75f}) {
                        std::array<float, 3> m;
                        for (int j = 0; j < 3; j++) m[size_t(j)] = d.points[p][size_t(j)] * (1 - t) + d.points[q][size_t(j)] * t;
                        d.touch.push_back(m);
                    }
            known.push_back(k);
            out.nodes.push_back(d.node);
            out.kinds.push_back(std::move(d));
        }
        auto angle = [](uint32_t half) { return float(int16_t(half)) * (3.14159265f / 32768.0f); };
        const float yaw = angle(u32(scud, a) & 0xFFFF), pitch = angle(u32(scud, a + 4) >> 16);
        const float cy = std::cos(yaw), sy = std::sin(yaw), cp = std::cos(pitch), sp = std::sin(pitch);
        out.places.push_back({int(kind), {cy, 0, -sy, sp * sy, cp, sp * cy, cp * sy, -sp, cp * cy, f32(scud, a + 8), f32(scud, a + 12), f32(scud, a + 16)}});
    }
    if (out.places.empty()) return out;
    for (uint32_t i = 0; i < quad_count; i++) {
        Quad q;
        for (uint32_t j = 0; j < 4; j++) {
            q.x[j] = f32(scud, quads + 0x40 * i + 8 * j);
            q.z[j] = f32(scud, quads + 0x40 * i + 8 * j + 4);
            q.y[j] = f32(scud, quads + 0x40 * i + 0x20 + 4 * j);
        }
        out.ground.push_back(q);
    }
    return out;
}

void Game::reset(const Layout& l) {
    bodies.clear();
    last.clear();
    for (const Place& p : l.places) {
        Body s;
        s.kind = p.kind;
        std::memcpy(s.rot, p.m, sizeof s.rot);
        float m[3];
        turned(s, l.kinds[size_t(p.kind)].middle, m);
        for (int j = 0; j < 3; j++) s.at[j] = p.m[9 + j] + m[j];
        bodies.push_back(s);
    }
}

bool Game::step(const Layout& l, const std::vector<Car>& cars, std::vector<uint32_t>& sounds) {
    bool player = false;
    for (Body& s : bodies) {
        if (s.gone) continue;
        const Kind& k = l.kinds[size_t(s.kind)];
        if (s.hushed) s.hushed--;
        const Car* near[4];
        int count = 0;
        for (const Car& c : cars) {
            const float d[3] = {c.at[0] - s.at[0], c.at[1] - s.at[1], c.at[2] - s.at[2]};
            if (dot(d, d) < REACH * REACH && count < 4) near[count++] = &c;
        }
        if (s.asleep && !count) continue;
        float road[3], n[3];
        const bool floor = ground(l, s.at, road, n);
        for (int sub = 0; sub < SUB; sub++) {
            for (int c = 0; c < count; c++) {
                float at[3];   // where the car was in this part of the frame
                for (int i = 0; i < 3; i++) at[i] = near[c]->at[i] - near[c]->vel[i] * DT * float(SUB - 1 - sub);
                if (!hit(s, k, *near[c], at)) continue;
                s.asleep = false;
                s.still = 0;
                if (near[c] != cars.data()) continue;
                player = true;
                if (!s.hushed) sounds.push_back(k.sound);
                s.hushed = int(QUIET);
            }
            if (s.asleep) continue;
            s.vel[1] -= GRAVITY * DT;
            if (floor) {
                float deep = 0;
                const float still[3] = {};
                for (const auto& p : k.points) {
                    float r[3], d[3];
                    turned(s, p.data(), r);
                    for (int i = 0; i < 3; i++) d[i] = s.at[i] + r[i] - road[i];
                    const float under = dot(d, n);
                    if (under >= 0) continue;
                    deep = std::fmin(deep, under);
                    contact(s, k, r, n, still, k.bounce, std::fmax(k.friction, GRIP));
                }
                for (int i = 0; i < 3; i++) s.at[i] -= n[i] * std::fmax(deep, -0.2f) * 0.5f;
            }
            const float w = std::sqrt(dot(s.spin, s.spin));
            if (w > SPIN_MOST) for (float& x : s.spin) x *= SPIN_MOST / w;
            for (int i = 0; i < 3; i++) s.at[i] += s.vel[i] * DT;
            turn(s, DT);
        }
        if (s.asleep) continue;
        if (!floor && s.vel[1] < -25.0f) s.gone = true;   // off the course's ground: falls out of sight (2.5 s), as Scud drops it
        const bool slow = dot(s.vel, s.vel) < 0.15f * 0.15f && dot(s.spin, s.spin) < 0.25f * 0.25f;
        s.still = slow ? s.still + 1 : 0;
        if (s.still >= 30) {
            s.asleep = true;
            for (int i = 0; i < 3; i++) s.vel[i] = s.spin[i] = 0;
        }
    }
    return player;
}

void Game::frame(const Model3& b, const Layout& l, std::vector<uint32_t>& sounds) {
    const uint8_t mode = b.ram[MODE];
    if (mode < 0x0f || bodies.size() != l.places.size()) reset(l);   // before each race: all standing
    if (bodies.empty() || mode < 0x0f) return;
    std::vector<Car> cars;
    std::vector<float> now;
    const bool known = last.size() == CARS * 3;
    for (uint32_t c = 0; c < CARS; c++) {
        const uint32_t a = CAR + c * CAR_STRIDE;
        Car k{};
        for (int i = 0; i < 3; i++) {
            k.at[i] = busf(b, a + 0x1C + 4 * uint32_t(i));
            now.push_back(k.at[i]);
            if (known) k.vel[i] = (k.at[i] - last[c * 3 + size_t(i)]) * RATE;
        }
        if (dot(k.vel, k.vel) > 200.0f * 200.0f) std::memset(k.vel, 0, sizeof k.vel);   // put somewhere else: not a speed
        auto angle = [&](uint32_t at) { return float(int16_t(b.ram[at] << 8 | b.ram[at + 1])) * (3.14159265f / 32768.0f); };
        const float pitch = angle(a + 0x28), yaw = angle(a + 0x2A);
        const float ahead[3] = {-std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)};
        const float side[3] = {std::cos(yaw), 0, -std::sin(yaw)};
        std::memcpy(k.ahead, ahead, sizeof ahead);
        std::memcpy(k.side, side, sizeof side);
        cross(side, ahead, k.up);
        cars.push_back(k);
    }
    last = now;
    static const long print = getenv("M3_PRINT_SIGNS") ? atol(getenv("M3_PRINT_SIGNS")) : 0;   // debug: each hit; N > 1: the loose ones every N frames
    std::vector<uint32_t> heard;
    std::vector<uint8_t> slept;
    if (print) for (const Body& s : bodies) slept.push_back(s.asleep);
    step(l, cars, heard);
    if (print)
        for (size_t i = 0; i < bodies.size(); i++) {
            const Body& s = bodies[i];
            const bool start = slept[i] && !s.asleep, stop = !slept[i] && s.asleep, trace = print > 1 && !s.asleep && !s.gone && b.frame % uint64_t(print) == 0;
            if (start || stop || trace)
                fprintf(stderr, "sign %zu f%llu %s: %.1f %.1f %.1f, up %.2f, %.1f a second, spin %.1f%s\n", i, (unsigned long long)b.frame, start ? "hit" : stop ? "rests" : "at",
                        s.at[0], s.at[1], s.at[2], s.rot[4], std::sqrt(dot(s.vel, s.vel)), std::sqrt(dot(s.spin, s.spin)), start && s.hushed ? " (the player)" : "");
        }
    if (mode < 0x15) sounds.insert(sounds.end(), heard.begin(), heard.end());
}

void Game::objects(const Layout& l, std::vector<bowling::Object>& out) const {
    if (bodies.size() != l.places.size()) return;
    for (size_t n = 0; n < bodies.size(); n++) {
        const Body& s = bodies[n];
        if (s.gone) continue;
        const Kind& k = l.kinds[size_t(s.kind)];
        bowling::Object o{k.node, {}};
        std::memcpy(o.m, s.rot, sizeof s.rot);
        float m[3];
        turned(s, k.middle, m);
        for (int j = 0; j < 3; j++) { o.m[9 + j] = s.at[j] - m[j]; o.home[j] = l.places[n].m[9 + j]; }
        o.has_home = true;
        out.push_back(o);
    }
}

} // namespace m3::signs
