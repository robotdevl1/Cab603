// Daytona's additions to the scene walk (race_extras.h). Moved from the
// core's walk (scene.cpp) as they were, core split phase 1 step 3b
// (TECHNICAL 18): the walk now calls these through SceneExtras.
#include "race_extras.h"
#include "dome.h"
#include "core/video/scene.h"
#include "core/board/real3d.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>

namespace m3 {

namespace {
constexpr uint32_t TOY_KEEP = 8;      // pictures a car the game left out keeps its toy
constexpr float TOY_KEEP_NEAR = 40;   // ... within this of the eye
constexpr float TOY_BODY_UP = 0.16f;  // Daytona's car body: this far above its place (+ a crash clip's lift)
constexpr float TOY_BODY_ASIDE = 0.08f;   // ... within this in x, z: an AI car's (<= 0.06, in a flip; smoke at the body's height from 0.118)
constexpr float TOY_BODY_ASIDE_0 = 0.13f; // the player's (its body shakes 0.1 aside; smoke from 0.165)
constexpr float TOY_BODY_NEAR = 0.1f;     // ... and in height

// within 0.5 (x, z) of the stretch a car went along since the last picture
// (c: x, y, z now, then a picture ago; the display list may place it at
// either end), from 2 below to 8 above
bool near_stretch(const float* c, const float* t, float aside = 0.5f) {
    const float* l = c + 3;
    const float dx = c[0] - l[0], dz = c[2] - l[2], len2 = dx * dx + dz * dz;
    float u = len2 > 1e-6f ? ((t[0] - l[0]) * dx + (t[2] - l[2]) * dz) / len2 : 1.0f;
    u = std::clamp(u, 0.0f, 1.0f);
    const float px = l[0] + u * dx - t[0], pz = l[2] + u * dz - t[2];
    // up to 8 above: a flipped car's body rises ~3.6 over its place at
    // 310 km/h (bug 15: the tank's hit lost the toy in the air)
    const float dy = t[1] - c[1];
    return px * px + pz * pz < aside * aside && dy > -2.0f && dy < 8.0f;
}

// the world position of the eye of a world -> view matrix (row vectors:
// view = world * m): the point that lands on the origin, -t * inverse(R)
void camera_pos(const float a[4][4], float out[3]) {
    float c00 = a[1][1] * a[2][2] - a[1][2] * a[2][1], c01 = a[1][2] * a[2][0] - a[1][0] * a[2][2], c02 = a[1][0] * a[2][1] - a[1][1] * a[2][0];
    float det = a[0][0] * c00 + a[0][1] * c01 + a[0][2] * c02;
    if (!(std::fabs(det) > 1e-20f)) { out[0] = out[1] = out[2] = 0; return; }
    float inv[3][3] = {
        {c00 / det, (a[0][2] * a[2][1] - a[0][1] * a[2][2]) / det, (a[0][1] * a[1][2] - a[0][2] * a[1][1]) / det},
        {c01 / det, (a[0][0] * a[2][2] - a[0][2] * a[2][0]) / det, (a[0][2] * a[1][0] - a[0][0] * a[1][2]) / det},
        {c02 / det, (a[0][1] * a[2][0] - a[0][0] * a[2][1]) / det, (a[0][0] * a[1][1] - a[0][1] * a[1][0]) / det}};
    for (int j = 0; j < 3; j++) out[j] = -(a[3][0] * inv[0][j] + a[3][1] * inv[1][j] + a[3][2] * inv[2][j]);
}

// light along the track (TECHNICAL 5d "Light along the track"): a probe's sun
// and sky seen to the car's sun and ambient scales. Sky is measured against
// an open road's (about half the sky: walls, banks, hills); the sun's
// blocking leaves `fill` of it (bounced light), as on the scenery's own
// baked shadows (2b); the ambient keeps a floor (a tunnel dark, not black)
constexpr float PROBE_FILL = 0.3f;   // a covered place keeps this much of the sun's light (bounced light)
float probe_floor() {
    static const float f = getenv("M3_PROBE_FLOOR") ? float(atof(getenv("M3_PROBE_FLOOR"))) : 0.35f;   // debug: tuning
    return f;
}
float probe_fill() {
    static const float f = getenv("M3_PROBE_FILL") ? float(atof(getenv("M3_PROBE_FILL"))) : PROBE_FILL;   // debug: tuning
    return f;
}
// a scenery vertex's (baked at the vertex, over its own side: an open
// wall sees half the sky) and a car's (its probes'), alike since the
// scenery has its own shadows (2b): a covered place keeps `fill` of the sun
void scenery_scales(float sun, float sky, float& sun_k, float& amb_k) {
    const float open = std::min(1.0f, sky / 0.5f);
    sun_k = probe_fill() + (1.0f - probe_fill()) * sun;
    amb_k = probe_floor() + (1.0f - probe_floor()) * open;
}
// the scenery's baked bytes (sun, sky) to scales (Substitute::scales): [b]
// the sun's, [256 + b] the ambient's; the same sums as scenery_scales
const float* baked_scales() {
    static const std::array<float, 512> t = [] {
        std::array<float, 512> a{};
        for (int b = 0; b < 256; b++) {
            float sun_k, amb_k;
            scenery_scales(b / 255.0f, b / 255.0f, sun_k, amb_k);
            a[size_t(b)] = sun_k;
            a[256 + size_t(b)] = amb_k;
        }
        return a;
    }();
    return t.data();
}
}

const RaceExtras* race_extras(const Scene& s) { return dynamic_cast<const RaceExtras*>(s.extras.get()); }

RaceExtras& race_extras(Scene& s) {
    if (auto* x = dynamic_cast<RaceExtras*>(s.extras.get())) return *x;
    auto x = std::make_shared<RaceExtras>();
    s.extras = x;
    return *x;
}

void RaceExtras::begin(uint32_t picture) const {
    RaceState& t = *st;
    // the cars' viewports: this picture's become the last's (none after a
    // picture without these extras, as when the core kept them)
    if (picture == t.last_picture + 1) std::copy(std::begin(t.car_tops[0]), std::end(t.car_tops[0]), t.car_tops[1]);
    else std::fill(std::begin(t.car_tops[1]), std::end(t.car_tops[1]), 0u);
    std::fill(std::begin(t.car_tops[0]), std::end(t.car_tops[0]), 0u);
    t.picture = t.last_picture = picture;
    t.live = t.car_shadow;
    t.reflect = t.reflections;
    t.wet = t.wet_road;
    t.full = t.full_sun;
    t.lamps = t.headlights;
    t.car_places.clear();
    t.player_placed = false;
    t.car_parts.clear();
    t.part_open = t.have_view = false;
    t.baked_on = t.baked_light;
    t.flames_on = t.flame_light;
    sky_x = -1;
    static const bool print_toys = getenv("M3_PRINT_TOYS") != nullptr;   // debug: pictures apart in the toys' printout
    if (print_toys && !toy_cars.empty()) fprintf(stderr, "toys: picture %u\n", picture);
}

SceneExtras::At RaceExtras::at_node(NodeAsk& a) const {
    if (!pack) return At::Walk;
    bool cars_viewport = false;
    for (int f = 0; f < 2 && !cars_viewport; f++)
        for (uint32_t t : st->car_tops[f])
            if (t && t == a.top) cars_viewport = true;
    return pack->at_node(a, cars_viewport, attract, challenge);
}

void RaceExtras::substitute(Scene& s, const float cam[3], const float view[4][4], Substitute& out) const {
    if (!pack) return;
    pack->substitute(*this, cam, view, st->baked_on, out);
    // the attract's layer behind the 3D is black (a race's is blue), and PE's sky, kept there, ends at
    // the top of its low cameras' picture: the colour of that sky's top behind it all (issue #15)
    if (attract) s.backdrop = 0x152fe9;
    out.scales = baked_scales();
}

// a Scud pack's light (TECHNICAL 5d "Light along the track", "Flame light"):
// the viewports below the HUD's are lit when the pack has its own light and
// probes, and "Baked light" is on
void RaceExtras::viewport_light(int pri, ViewportLight& vl) const {
    vl.lit = st->baked_on && pack && pack->own_light && !pack->probes.empty() && pri < 3;
    // the game's own self-lit see-through polygons (tyre smoke, spray: drawn
    // in viewports of their own, near the camera): the ambient scale of the
    // probe under the camera, so smoke is not white in the dark
    if (vl.lit && pack->nearest >= 0 && size_t(pack->nearest) < pack->samples()) {
        const float* q = &pack->probes[(size_t(pack->nearest) * DomePack::LANES + DomePack::LANES / 2) * DomePack::PROBE];
        float ks;
        if (q[4] >= 0) scenery_scales(q[3], q[4], ks, vl.self);
    }
}

// a car's light: the probes' at its world place
bool RaceExtras::car_light(const CarNode& cn, float& sun_k, float& amb_k) const {
    const float* at = cn.own[3];
    float sun, sky;
    static const bool print = getenv("M3_PRINT_PROBE") != nullptr;   // debug: each car's light
    if (pack->probe_at(at, sun, sky)) {
        scenery_scales(sun, sky, sun_k, amb_k);
        if (print) fprintf(stderr, "probe dl %06x at %.1f %.1f %.1f: sun %.2f sky %.2f -> x%.2f x%.2f\n", cn.addr, at[0], at[1], at[2], sun, sky, sun_k, amb_k);
        return true;
    }
    if (print) {
        float best = 1e30f; const float* bq = nullptr;
        for (size_t k = 0; k * DomePack::PROBE < pack->probes.size(); k++) {
            const float* q = &pack->probes[k * DomePack::PROBE];
            if (q[4] < 0) continue;
            const float d = (q[0] - at[0]) * (q[0] - at[0]) + (q[1] - at[1]) * (q[1] - at[1]) + (q[2] - at[2]) * (q[2] - at[2]);
            if (d < best) { best = d; bq = q; }
        }
        if (bq) fprintf(stderr, "probe miss dl %06x at %.1f %.1f %.1f: nearest %.1f %.1f %.1f (%.1f away)\n", cn.addr, at[0], at[1], at[2], bq[0], bq[1], bq[2], std::sqrt(best));
    }
    return false;
}

// the cars' headlights and tail lights (the setting "Headlights"; TECHNICAL
// 15): the nearest cars', as bright as it is dark where each is, by the sky
// its probes see (only a viewport lit by a pack's baked light asks: Scud's tunnels, MEDIUM's hall)
void RaceExtras::add_lamps(const float wv[4][4], std::vector<float>& out) const {
    struct Car { float d, dark; const float* at; };
    std::vector<Car> near;
    for (size_t i = 0; i * 6 + 5 < lamp_cars.size(); i++) {
        const float* p = &lamp_cars[i * 6];
        float d = 0, sun, sky;
        for (int j = 0; j < 3; j++) { const float v = p[0] * wv[0][j] + p[1] * wv[1][j] + p[2] * wv[2][j] + wv[3][j]; d += v * v; }
        if (d > LAMPS_WITHIN * LAMPS_WITHIN || !pack->probe_at(p, sun, sky)) continue;
        const float dark = 1.0f - std::clamp((std::max(sky, 0.5f * sun) - 0.08f) / 0.25f, 0.0f, 1.0f);
        if (dark > 0.01f) near.push_back({i ? d : -1.0f, dark, p});   // (car 0, the player's, always)
    }
    std::sort(near.begin(), near.end(), [](const Car& a, const Car& b) { return a.d < b.d; });
    if (near.size() > LAMPS_MOST) near.resize(LAMPS_MOST);
    for (const Car& c : near) {
        const float *p = c.at, *f = c.at + 3;
        auto put = [&](float along, float up, float radius, float r, float g, float b, bool cone) {
            float at[3], way[3];
            const float down = cone ? -0.05f : 0.0f;   // (dipped)
            for (int j = 0; j < 3; j++) {
                at[j] = (p[0] + f[0] * along) * wv[0][j] + (p[1] + f[1] * along + up) * wv[1][j] + (p[2] + f[2] * along) * wv[2][j] + wv[3][j];
                way[j] = f[0] * wv[0][j] + (f[1] + down) * wv[1][j] + f[2] * wv[2][j];
            }
            out.insert(out.end(), {at[0], at[1], at[2], radius, r * c.dark, g * c.dark, b * c.dark, cone ? spot_way(way) : 0.0f});
        };
        put(1.8f, 0.7f, 70.0f, 2.0f, 1.87f, 1.55f, true);
        put(-3.2f, 0.6f, 6.0f, 0.65f, 0.05f, 0.03f, false);
    }
}

// flame light (proof of concept, TECHNICAL 5d "Flame light"): the pack's
// flames as point lights, the nearest to a point ahead of the eye first, at most M3_FLAME_MAX
// (8) within 150, each flickering on the pictures' clock
void RaceExtras::lights(const float wv[4][4], int pri, std::vector<float>& out) const {
    if (st->lamps) add_lamps(wv, out);
    if (!st->flames_on || pack->flames.empty()) return;
    static const float radius = getenv("M3_FLAME_R") ? float(atof(getenv("M3_FLAME_R"))) : 40.0f;
    static const float power = getenv("M3_FLAME_I") ? float(atof(getenv("M3_FLAME_I"))) : 2.5f;
    static const float ahead = getenv("M3_FLAME_AHEAD") ? float(atof(getenv("M3_FLAME_AHEAD"))) : 30.0f;
    struct L { float d, p[3]; uint32_t i; };
    std::vector<L> near;
    for (size_t i = 0; i * 3 < pack->flames.size(); i++) {
        const float* f = &pack->flames[i * 3];
        L l{};
        for (int j = 0; j < 3; j++) l.p[j] = f[0] * wv[0][j] + f[1] * wv[1][j] + f[2] * wv[2][j] + wv[3][j];
        const float z = l.p[2] + ahead;   // measured from a little ahead of the eye: a flame beside or behind it lights little of the picture
        l.d = l.p[0] * l.p[0] + l.p[1] * l.p[1] + z * z;
        l.i = uint32_t(i);
        if (l.d < 150.0f * 150.0f && l.p[2] < radius) near.push_back(l);   // (one further behind the eye lights nothing in the picture)
    }
    std::sort(near.begin(), near.end(), [](const L& a, const L& b) { return a.d < b.d; });
    static const size_t most = getenv("M3_FLAME_MAX") ? size_t(atoi(getenv("M3_FLAME_MAX"))) : 8;   // cost: each pixel looks at every light (HD 620: ~1 ms a light at 1080p)
    if (near.size() > most) near.resize(most);
    if (getenv("M3_PRINT_FLAMES")) {   // debug: the lights put in this viewport
        fprintf(stderr, "flame lights pri %d: %zu", pri, near.size());
        for (size_t k = 0; k < near.size() && k < 4; k++) fprintf(stderr, " (%.1f %.1f %.1f)", near[k].p[0], near[k].p[1], near[k].p[2]);
        fprintf(stderr, "\n");
    }
    const float t = float(st->picture);   // pictures built: the flicker's clock
    for (const L& l : near) {
        // a flame's flicker: two slow waves and a fast one, each flame its own
        const float k = 0.82f + 0.10f * std::sin(t * 0.31f + l.i * 1.7f) + 0.05f * std::sin(t * 0.83f + l.i * 3.1f) + 0.03f * std::sin(t * 2.3f + l.i * 0.7f);
        const float c[3] = {1.0f * power * k, 0.55f * power * k, 0.22f * power * k};
        out.insert(out.end(), {l.p[0], l.p[1], l.p[2], radius, c[0], c[1], c[2], 0.0f});
    }
}

// SB's special cars (TECHNICAL 15): in the near chase view the world's
// camera goes where Scud's chase camera sits for that toy (up and back
// for the bus, nearer for the cat), from where the toy was the picture
// before; the HUD's viewports (priority 3) stay
void RaceExtras::viewport_begin(int pri, float eye[3]) const {
    RaceState& t = *st;
    t.toys_drawn = 0;
    t.toy_parent_ok = false;
    t.player_toy_pushed = false;
    if (pri < 3 && player_toy >= 0 && pack && pack->toy_cam.size() == 256 * 3 && t.player_toy_build + 2 >= t.picture && t.player_toy_build != ~0u) {
        const float* e = &pack->toy_cam[size_t(player_toy & 255) * 3];
        const float* q = t.player_toy_at;
        const float d = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]);
        if (player_toy_goal && q[2] < 0 && d > 0.05f && d < 12.0f && e[2] > 1.0f) {
            // the goal's orbit (GOAL! on; Daytona's camera circles its car 1.6-5.1
            // away): the eye pushed out along its line to the toy, the orbit as
            // much wider as Scud's chase camera is for that toy, never nearer
            // than 0.85 of that camera's distance nor 3 (the bus is 9.6 long,
            // 3.4 tall, the tank 3.7 long: the eye was inside them)
            const float scud = std::sqrt(e[1] * e[1] + e[2] * e[2]);
            const float k = std::max(std::max(1.0f, scud / 4.25f), std::max(3.0f, 0.85f * scud) / d);
            for (int j = 0; j < 3; j++) eye[j] = (k - 1) * q[j];
            t.player_toy_pushed = true;
        } else if (!player_toy_goal && q[2] < 0 && d > 3.0f && d < 12.0f && e[2] > 1.0f) {
            // Daytona's far chase (VIEW4, ~6.6 away; the near one ~4.2) as much farther
            const float k = std::max(1.0f, d / 4.25f);
            eye[1] = k * e[1] - q[1];   // (y grows downward here)
            eye[2] = -k * e[2] - q[2];
        }
    }
}

SceneExtras::Car RaceExtras::at_car_node(const CarNode& cn, SceneDraw& d) const {
    RaceState& t = *st;
    const auto& own = cn.own;
    // a display-list node at the player's car: its viewport is the cars'
    // (in a crash's flip the body swings up to 2.35 aside of the car's place: issue #13;
    // not what lies at the world's origin, as scenery does)
    if (pack && player_car.size() == 6 && cn.placed && !cn.moved_only && (own[3][0] != 0 || own[3][2] != 0) && near_stretch(player_car.data(), own[3], 3.0f))
        for (uint32_t& top : t.car_tops[0]) {
            if (top == cn.top) break;
            if (!top) { top = cn.top; break; }
        }
    t.follow = d.scene().blurred;
    if ((t.live || t.reflect || t.wet || t.follow) && cn.placed && !cn.moved_only && live_shadow_node(cn, d) && t.live) return Car::Hide;
    if (toy_cars.empty() || !pack || pack->toy_first.empty()) return Car::Walk;
    // SUPER BEGINNER's toys (TECHNICAL 15): a node of one of Daytona's AI
    // cars (its own matrix puts it at the car's place: body, shadow,
    // wheels) is not drawn; the car's toy is drawn once at the first
    const bool placed = cn.placed;
    const int n = placed ? toy_car_at(own[3]) : -1;
    static const bool print_near = getenv("M3_PRINT_TOY_NEAR") != nullptr;   // debug: car nodes within 4 units of the player's car
    if (print_near && placed && toy_cars.size() >= 6) {
        const float dx = own[3][0] - toy_cars[0], dy = own[3][1] - toy_cars[1], dz = own[3][2] - toy_cars[2];
        if (dx * dx + dy * dy + dz * dz < 16) fprintf(stderr, "near player: dl %06x depth 2 at %+.2f %+.2f %+.2f car %d z %+.2f %+.2f %+.2f\n", cn.addr, dx, dy, dz, n, own[2][0], own[2][1], own[2][2]);   // z: the node's forward axis
    }
    // the player's wheels are nodes of their own ~1.56 from its place: left
    // out with it when it is a toy (an AI car's nodes are at its own place)
    bool player_wheel = false;
    if (n < 0 && placed && player_toy >= 0 && toy_cars.size() >= 6) {
        const float dx = own[3][0] - toy_cars[0], dy = own[3][1] - toy_cars[1], dz = own[3][2] - toy_cars[2];
        player_wheel = dx * dx + dz * dz < 1.8f * 1.8f && std::fabs(dy) < 1.5f;
    }
    if (!(n > 0 || (n == 0 && player_toy >= 0) || player_wheel)) return Car::Walk;
    // drawn at the body's matrix (rows of one length, square to each
    // other), not the shadow's (flattened on the road)
    auto dot = [&](int a, int b) { return own[a][0] * own[b][0] + own[a][1] * own[b][1] + own[a][2] * own[b][2]; };
    const float l = dot(0, 0);
    bool rigid = l > 1e-6f;
    for (int a = 0; a < 3 && rigid; a++) {
        rigid = std::fabs(dot(a, a) / l - 1.0f) < 0.05f;
        for (int b = a + 1; b < 3 && rigid; b++) rigid = std::fabs(dot(a, b)) / l < 0.05f;
    }
    // the toy goes only on the body's own node: at the car's place (x,
    // z) now or a picture ago, 0.16 above it plus the lift of a crash
    // clip (bowling::car_lifts). Others there are hidden but carry no
    // toy: smoke puffs (rigid, turned, up to ~3 above, 0.04-0.6 aside)
    // listed before the body made it jump and turn for a picture (TECHNICAL
    // 15 "The toys turning and jumping"); the player's 0x800dac / 0x800eba
    // ("SB's special drawn twice"). A car with no body this picture keeps
    // its toy from the last (viewport_end).
    if (rigid && n >= 0 && n < 64 && !(t.toys_drawn >> n & 1)) {
        bool body = false;
        for (int e = 0; e < 2 && !body; e++) {
            const float* p = &toy_cars[size_t(n) * 6 + size_t(e) * 3];
            const float lift = toy_lifts.size() > size_t(n) * 2 + 1 ? toy_lifts[size_t(n) * 2 + size_t(e)] : 0.0f;
            const float ex = own[3][0] - p[0], ez = own[3][2] - p[2], up = own[3][1] - p[1] - TOY_BODY_UP - lift;
            const float aside = n == 0 ? TOY_BODY_ASIDE_0 : TOY_BODY_ASIDE;
            body = ex * ex + ez * ez < aside * aside && std::fabs(up) < TOY_BODY_NEAR;
        }
        static const bool print_body = getenv("M3_PRINT_TOY_BODY") != nullptr;   // debug: each rigid node at a toy's car: taken as its body or not
        if (print_body) {
            const float* p = &toy_cars[size_t(n) * 6];
            const float lift = toy_lifts.size() > size_t(n) * 2 ? toy_lifts[size_t(n) * 2] : 0.0f;
            fprintf(stderr, "toy body f%llu: car %d dl %06x %s aside %.3f up %.2f lift %.2f node %.3f %.3f now %.3f %.3f last %.3f %.3f\n", (unsigned long long)board_frame, n, cn.addr, body ? "body" : "not ",
                    std::sqrt((own[3][0] - p[0]) * (own[3][0] - p[0]) + (own[3][2] - p[2]) * (own[3][2] - p[2])), own[3][1] - p[1] - TOY_BODY_UP, lift, own[3][0], own[3][2], p[0], p[2], p[3], p[5]);
        }
        if (body && !cn.moved_only) {
            t.toys_drawn |= 1ull << n;
            draw_toy(n, d);
            toy_drawn_at(n, own, cn.parent);
        }
    }
    return Car::Hide;
}

// Live shadows (TECHNICAL 5d "The cars' live shadows"). A car's nodes are
// depth-2 display-list nodes, as much of the scenery is: the game's own shadow
// node (flattened, at exactly the body's place) says where an AI car is, the
// board where the player's is. Every node is noted here, and built() takes
// those at a car (reflections go by the same places). True: the game's shadow,
// left out with live shadows (the live one stands for it)
bool RaceExtras::live_shadow_node(const CarNode& cn, SceneDraw& d) const {
    RaceState& t = *st;
    const auto& own = cn.own;
    t.part_open = false;
    auto dot = [&](int a, int b) { return own[a][0] * own[b][0] + own[a][1] * own[b][1] + own[a][2] * own[b][2]; };
    const float l0 = dot(0, 0), l1 = dot(1, 1), l2 = dot(2, 2);
    if (!(l0 > 1e-6f)) return false;
    // (SB's toys keep the shadows recorded with them)
    if (!toy_cars.empty() && pack && !pack->toy_first.empty()) {
        const int n = toy_car_at(own[3]);
        if (n > 0 || (n == 0 && player_toy >= 0)) return false;
    }
    float view[3];
    d.top_view(view);
    const float up_k = l1 > 1e-9f ? 1.0f / std::sqrt(l1) : 0.0f;
    const float up[3] = {own[1][0] * up_k, own[1][1] * up_k, own[1][2] * up_k};
    const float al_k = l2 > 1e-9f ? 1.0f / std::sqrt(l2) : 0.0f;
    const float al[3] = {own[2][0] * al_k, own[2][1] * al_k, own[2][2] * al_k};
    if (!t.have_view) {
        const auto c = d.coord();
        for (int r = 0; r < 4; r++)
            for (int j = 0; j < 3; j++)
                t.world_view[r][j] = cn.parent[r][0] * c[0][j] + cn.parent[r][1] * c[1][j] + cn.parent[r][2] * c[2][j] + (r == 3 ? c[3][j] : 0.0f);
    }
    const bool sides = l0 > 0.8f && l0 < 1.25f && std::fabs(l2 / l0 - 1.0f) < 0.05f && std::fabs(dot(0, 2)) / l0 < 0.05f;
    static const bool print_shadow = getenv("M3_PRINT_SHADOW") != nullptr;   // debug: the game's shadow nodes met, and the bodies (a place for M3_PLAYER_CAR)
    if (print_shadow && sides && std::fabs(l1 / l0 - 1.0f) < 0.05f) fprintf(stderr, "body dl %06x mat %u at %.2f %.2f %.2f, %.1f deep\n", cn.addr, cn.matrix, own[3][0], own[3][1], own[3][2], -view[2]);
    if (sides && l1 > 0.0025f * l0 && l1 < 0.04f * l0 && cn.child && !(cn.child >> 24)) {
        t.have_view = true;
        if (print_shadow) fprintf(stderr, "shadow dl %06x mat %u child %06x at %.1f %.1f %.1f, %.1f deep\n", cn.addr, cn.matrix, cn.child, own[3][0], own[3][1], own[3][2], -view[2]);
        t.car_places.push_back({{own[3][0], own[3][1], own[3][2]}, {up[0], up[1], up[2]}, {al[0], al[1], al[2]}});
        return true;
    }
    t.car_parts.push_back({{own[3][0], own[3][1], own[3][2]}, {view[0], view[1], view[2]}, {up[0], up[1], up[2]}, {al[0], al[1], al[2]}, uint32_t(d.scene().instances.size()), 0});
    t.part_open = true;
    t.part_player = sides && std::fabs(l1 / l0 - 1.0f) < 0.05f && player_car.size() == 6 && near_stretch(player_car.data(), own[3]);
    return false;
}

// the walk done: the cars' models marked (casters, reflecting), the sun chosen
void RaceExtras::built(Scene& s) const {
    RaceState& t = *st;
    s.shadow.level = t.live;
    s.reflections = t.reflect;
    if (t.reflect && pack && !pack->own_light) s.reflect_sky = {{0.62f, 0.68f, 0.74f}, {0.4f, 0.47f, 0.56f}};   // the dome: its glass and white beams
    else if (t.reflect && pack && player_car.size() >= 3) {   // a Scud course: under a roof the sky goes, by what the player's probes see of it
        float sun, sky;
        if (pack->probe_at(player_car.data(), sun, sky)) {
            const float open = std::clamp((sky - 0.05f) / 0.35f, 0.0f, 1.0f);
            static constexpr float roof[3] = {0.07f, 0.055f, 0.045f};
            for (int j = 0; j < 3; j++) {
                s.reflect_sky.level[j] = roof[j] + (s.reflect_sky.level[j] - roof[j]) * open;
                s.reflect_sky.up[j] = roof[j] + (s.reflect_sky.up[j] - roof[j]) * open;
            }
        }
    }
    if (!(t.live || t.reflect || t.wet || t.follow) || !t.have_view || t.car_places.empty()) return;
    auto main_view = [&](const SceneViewport& v) { return v.priority == 0 && v.x <= 1.0f && v.x + v.w >= 495.0f; };
    std::vector<uint8_t> has_cars(s.viewports.size(), 0);
    // a car set down on the road (LIVE_DROP): not one the eye is in, and less and
    // less towards LIVE_RANGE, beyond which the game says no more where its cars are
    auto set_down = [&](const RaceState::CarPlace& c, float* down, float* at) {
        float away = 0;
        for (int j = 0; j < 3; j++) {
            const float v = c.at[0] * t.world_view[0][j] + c.at[1] * t.world_view[1][j] + c.at[2] * t.world_view[2][j] + t.world_view[3][j];
            if (at) at[j] = v;
            away += v * v;
        }
        away = std::sqrt(away);
        const float drop = LIVE_DROP * std::clamp(away - 2.0f, 0.0f, 1.0f) * std::clamp((LIVE_RANGE - away) / 30.0f, 0.0f, 1.0f);
        for (int j = 0; j < 3; j++) down[j] = -drop * (c.up[0] * t.world_view[0][j] + c.up[1] * t.world_view[1][j] + c.up[2] * t.world_view[2][j]);
    };
    auto move = [&](SceneInstance& in, const float* down) {
        for (int j = 0; j < 3; j++) {
            in.m[3][j] += down[j];   // (the smoothing goes by it)
            for (uint32_t k = in.first_opaque; k < in.first_opaque + in.opaque_count; k++) s.opaque[k].pos[j] += down[j];
            for (uint32_t k = in.first_alpha; k < in.first_alpha + in.alpha_count; k++) s.alpha[k].pos[j] += down[j];
        }
    };
    // the dark patches under the player's tyres: at its place, but by a parent's
    // matrix (no car part of its own); left up there they cut through the tyres
    if (t.live && !t.car_parts.empty())
        for (const RaceState::CarPlace& c : t.car_places) {
            float down[3], at[3];
            set_down(c, down, at);
            for (SceneInstance& in : s.instances) {
                if (in.opaque_count || !in.alpha_count || in.viewport >= s.viewports.size() || !main_view(s.viewports[in.viewport])) continue;
                if (std::fabs(in.m[3][0] - at[0]) > 0.05f || std::fabs(in.m[3][1] - at[1]) > 0.05f || std::fabs(in.m[3][2] - at[2]) > 0.05f) continue;
                const uint32_t i = uint32_t(&in - s.instances.data());
                bool part = false;
                for (const RaceState::CarPart& p : t.car_parts) part = part || (i >= p.first && i < p.first + p.count);
                if (!part) move(in, down);
            }
        }
    uint32_t models = 0;
    for (const RaceState::CarPart& p : t.car_parts) {
        const RaceState::CarPlace* car = nullptr;
        for (const RaceState::CarPlace& c : t.car_places) {   // (a wheel is ~1.6 from its car's place)
            const float x = p.at[0] - c.at[0], y = p.at[1] - c.at[1], z = p.at[2] - c.at[2];
            if (!car && x * x + z * z < 2.5f * 2.5f && std::fabs(y) < 2.0f) car = &c;
        }
        if (!car) continue;
        float down[3];
        set_down(*car, down, nullptr);
        for (uint32_t i = p.first; i < p.first + p.count && i < s.instances.size(); i++) {
            SceneInstance& in = s.instances[i];
            if (in.viewport >= s.viewports.size() || !main_view(s.viewports[in.viewport])) continue;
            // a car's size (scenery with its place by chance at a car's: no)
            bool small = true;
            auto reach = [&](const std::vector<SceneVertex>& vs, uint32_t first, uint32_t n) {
                for (uint32_t k = first; k < first + n && small; k++) {
                    const float x = vs[k].pos[0] - p.view[0], y = vs[k].pos[1] - p.view[1], z = vs[k].pos[2] - p.view[2];
                    small = x * x + y * y + z * z < 5.0f * 5.0f;
                }
            };
            reach(s.opaque, in.first_opaque, in.opaque_count);
            reach(s.alpha, in.first_alpha, in.alpha_count);
            if (!small) continue;
            in.dry = true;
            in.followed = t.follow && t.player_placed && car == &t.car_places[t.player_at];
            if (t.reflect) s.mark_reflects(in);
            if (!t.live) continue;
            s.mark_caster(in);
            move(in, down);
            has_cars[in.viewport] = 1;
            models++;
        }
    }
    if (t.wet && !(pack && !pack->toy_first.empty())) {   // (SUPER BEGINNER is indoors: dry)
        s.wet.on = true;
        std::copy(&t.world_view[0][0], &t.world_view[0][0] + 12, &s.wet.world[0][0]);
        s.mark_wet();
    }
    if (!models) return;
    // the scenery's sun: of the viewport with the most polygons that holds no
    // car (the cars have one of their own a few degrees off; the buildings'
    // painted shadows follow the scenery's)
    const SceneViewport* from = nullptr;
    for (int cars = 0; cars < 2 && !from; cars++)
        for (size_t i = 0; i < s.viewports.size(); i++) {
            const SceneViewport& v = s.viewports[i];
            if (!main_view(v) || has_cars[i] != cars || v.sun_intensity <= 0 || !v.opaque_count) continue;
            if (!from || v.opaque_count > from->opaque_count) from = &v;
        }
    if (!from) return;
    float sun[3];
    for (int r = 0; r < 3; r++) sun[r] = from->sun[0] * t.world_view[r][0] + from->sun[1] * t.world_view[r][1] + from->sun[2] * t.world_view[r][2];
    auto unit = [](float* v) {
        const float l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        if (l > 1e-6f) for (int j = 0; j < 3; j++) v[j] /= l;
        return l > 1e-6f;
    };
    if (!unit(sun)) return;
    // never lower than 40 degrees: a long shadow would show that only cars cast
    constexpr float LOW = 0.64f;
    if (sun[1] < LOW) {
        const float h = std::sqrt(sun[0] * sun[0] + sun[2] * sun[2]), k = h > 1e-3f ? std::sqrt(1 - LOW * LOW) / h : 0.0f;
        sun[0] *= k; sun[2] *= k; sun[1] = LOW;
        unit(sun);
    }
    // eased: the course's stretches have suns of their own, and the biggest viewport changes
    if (t.sun_picture + 1 == t.picture)
        for (int j = 0; j < 3; j++) sun[j] = t.sun[j] + (sun[j] - t.sun[j]) * 0.08f;
    if (!unit(sun)) return;
    std::copy(sun, sun + 3, t.sun);
    t.sun_picture = t.picture;
    std::copy(sun, sun + 3, s.shadow.sun);
    std::copy(&t.world_view[0][0], &t.world_view[0][0] + 12, &s.shadow.world[0][0]);
    s.shadow.strength = LIVE_STRENGTH;
    s.shadow.contact = LIVE_CONTACT;
    // where they stand, the nearest first: their place, on the road, and a car's size
    std::vector<std::pair<float, SceneShadow::Foot>> feet;
    for (const RaceState::CarPlace& c : t.car_places) {
        float down[3], at[3];
        set_down(c, down, at);
        SceneShadow::Foot f;
        for (int j = 0; j < 3; j++) { f.at[j] = c.at[j] - 0.15f * c.up[j]; f.along[j] = c.along[j]; }
        for (int j = 0; j < 3; j++) f.side[j] = c.up[(j + 1) % 3] * c.along[(j + 2) % 3] - c.up[(j + 2) % 3] * c.along[(j + 1) % 3];
        f.half[0] = CAR_HALF_WIDTH; f.half[1] = CAR_HALF_LENGTH;
        feet.push_back({at[0] * at[0] + at[1] * at[1] + at[2] * at[2], f});
    }
    std::sort(feet.begin(), feet.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    s.shadow.feet.clear();
    for (const auto& f : feet) s.shadow.feet.push_back(f.second);
    s.shadow.range = LIVE_RANGE;
    s.shadow.on = true;
}

void RaceExtras::after_car_node(const CarNode&, uint32_t vertices, SceneDraw& d) const {
    RaceState& t = *st;
    if (t.part_open) {
        t.part_open = false;
        RaceState::CarPart& p = t.car_parts.back();
        p.count = uint32_t(d.scene().instances.size()) - p.first;
        // (the first only: in the attract's garage each of the crew is a node at the car's
        // place too, 600-2900 vertices, listed after the body; each laid a car's dark patch)
        if (t.part_player && vertices >= 600 && !t.player_placed) {
            t.player_at = t.car_places.size();
            t.player_placed = true;   // (a body, ~2000 in the chase view; a puff of tyre smoke, rigid and at the car's place too, has 6: bug 13)
            t.car_places.push_back({{p.at[0], p.at[1], p.at[2]}, {p.up[0], p.up[1], p.up[2]}, {p.along[0], p.along[1], p.along[2]}});
            t.have_view = true;
        }
    }
}

int RaceExtras::toy_car_at(const float* p) const {
    const size_t n = toy_cars.size() / 6;
    for (size_t i = 0; i < n; i++)
        if (near_stretch(&toy_cars[i * 6], p)) return int(i);
    return -1;
}

// The game leaves a car out of its picture for a frame or a few when the
// car's middle is at the edge of the view or just behind the eye; its own
// stock car would not be seen, but a longer toy (the bus) reaches into the
// picture and blinked. Such a car keeps its toy, at its place now with the
// rotation it last had (TECHNICAL 15 "Toys kept").
void RaceExtras::viewport_end(SceneDraw& d) const {
    RaceState& t = *st;
    if (!t.toy_parent_ok || d.room() <= 2) return;
    float eye[3];
    camera_pos(t.toy_parent, eye);
    const size_t n = std::min<size_t>(64, toy_cars.size() / 6);
    for (size_t c = 1; c < n; c++) {
        const RaceState::ToyMemo& tm = t.toy_memo[c];
        if (!tm.ok || (t.toys_drawn >> c & 1) || tm.build == t.picture || t.picture - tm.build > TOY_KEEP) continue;
        const float* p = &toy_cars[c * 6];
        const float dx = p[0] - eye[0], dy = p[1] - eye[1], dz = p[2] - eye[2];
        if (dx * dx + dy * dy + dz * dz > TOY_KEEP_NEAR * TOY_KEEP_NEAR) continue;
        float w[12];
        for (int r = 0; r < 4; r++)
            for (int k = 0; k < 3; k++) w[r * 3 + k] = tm.m[r * 3 + k] + (r == 3 ? p[k] : 0.0f);
        static const bool print = getenv("M3_PRINT_TOYS") != nullptr;
        if (print) fprintf(stderr, "toy kept: car %zu, %u pictures\n", c, t.picture - tm.build);
        t.toys_drawn |= 1ull << c;
        d.push(w, t.toy_parent);
        draw_toy(int(c), d);
        d.pop();
    }
}

void RaceExtras::toy_drawn_at(int n, const float own[4][4], const float parent[4][4]) const {
    RaceState& t = *st;
    static const bool print = getenv("M3_PRINT_TOY_YAW") != nullptr;   // debug: each toy's yaw and place where drawn
    if (print) fprintf(stderr, "toy yaw %u: car %d yaw %.1f at %.2f %.2f %.2f\n", t.picture, n, std::atan2(own[2][0], own[2][2]) * 57.3f, own[3][0], own[3][1], own[3][2]);
    RaceState::ToyMemo& tm = t.toy_memo[n];
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 3; c++) tm.m[r * 3 + c] = own[r][c] - (r == 3 ? toy_cars[size_t(n) * 6 + c] : 0.0f);
    tm.build = t.picture; tm.ok = true;
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++) t.toy_parent[r][c] = parent[r][c];
    t.toy_parent_ok = true;
}

// a toy at the car's matrix (the top): the recorded car's parts (TECHNICAL 15)
void RaceExtras::draw_toy(int car, SceneDraw& dr) const {
    RaceState& t = *st;
    const DomePack& d = *pack;
    const uint32_t* first = d.toy_first.data();
    if (d.toy_first.size() != 257 || d.toy_kinds.empty()) return;
    // the recorded game's car of the same number: its kind's parts; a kind
    // never recorded: another in turn
    size_t c = car == 0 && player_toy >= 0 ? size_t(player_toy) & 255 : d.toy_kinds[size_t(car) % d.toy_kinds.size()];
    if (first[c] == first[c + 1]) {
        size_t have = 0;
        for (size_t i = 0; i < DomePack::TOY_FLAME; i++) have += first[i] != first[i + 1];   // (not the flame, the shell)
        if (!have) return;
        size_t want = size_t(car) % have;
        for (c = 0; c < DomePack::TOY_FLAME; c++) if (first[c] != first[c + 1] && want-- == 0) break;
    }
    const float (*base)[4] = dr.top();
    static const bool print = getenv("M3_PRINT_TOYS") != nullptr;   // debug: each toy drawn
    if (print) fprintf(stderr, "toy: car %d as kind %zx (%u parts) at %.1f %.1f %.1f (view)\n", car, c, first[c + 1] - first[c],
                       base[3][0], base[3][1], base[3][2]);
    if (dr.room() <= 0) return;
    const float (*coord)[4] = dr.coord();
    if (car == 0) {   // where Daytona's camera has it (the shift taken off)
        float v[3];
        dr.top_view(v);
        for (int j = 0; j < 3; j++) t.player_toy_at[j] = v[j] - coord[3][j];
        static const bool print_at = getenv("M3_PRINT_PLAYER_TOY") != nullptr;   // debug: where the player's toy is, the camera's shift
        const float* e = d.toy_cam.size() == 256 * 3 ? &d.toy_cam[size_t(player_toy & 255) * 3] : nullptr;
        if (print_at) fprintf(stderr, "player toy %u (frame %llu): at %.2f %.2f %.2f, shift %.2f %.2f, Scud's camera %.2f %.2f %.2f\n", t.picture, (unsigned long long)board_frame, t.player_toy_at[0], t.player_toy_at[1], t.player_toy_at[2], coord[3][1], coord[3][2],
                              e ? e[0] : 0.f, e ? e[1] : 0.f, e ? e[2] : 0.f);
        t.player_toy_build = t.picture;
    }
    Scene& s = dr.scene();
    const size_t o0 = s.opaque.size(), i0 = s.instances.size();
    uint32_t from = first[c], to = first[c + 1];
    if (c < d.toy_cycle.size() && d.toy_cycle[c] && to > from) {
        // poses in turn (SB's cat special): by the player's distance travelled,
        // as Scud's cat runs (24 poses, 2 a frame at ~260 km/h: one each 0.6 units)
        if (t.counted != t.picture && player_car.size() >= 6) {
            const float* p = player_car.data();
            const float dx = p[0] - p[3], dz = p[2] - p[5], step = std::sqrt(dx * dx + dz * dz);
            if (step < 10) t.travelled = std::fmod(t.travelled + step, 1e4f);
            t.counted = t.picture;
        }
        from += uint32_t(t.travelled / 0.6f) % (to - from);
        to = from + 1;
    }
    // the in-car views (the car's place within 3 of the eye): the player's toy
    // not drawn (Daytona's car is left out all the same): the eye would be inside it
    if (car == 0) {
        const float* q = t.player_toy_at;
        if (!t.player_toy_pushed && q[0] * q[0] + q[1] * q[1] + q[2] * q[2] < 9.0f) from = to;
    }
    // the rocket boosting: one of its flame's frames, a new one each picture
    // (Scud's: frame & 7, in node order backwards), in the rocket's axes
    uint32_t flame = ~0u;
    const size_t fk = DomePack::TOY_FLAME;
    if (car == 0 && player_boost && c == DomePack::TOY_ROCKET && from < to && first[fk + 1] > first[fk])
        flame = first[fk] + (first[fk + 1] - first[fk] - 1 - t.picture % (first[fk + 1] - first[fk]));
    const uint64_t salt = uint64_t(car + 1) * 0x2545F4914F6CDD1Dull;   // a toy: its car's own (smoothing matches each car to itself)
    static const bool print_words = getenv("M3_PRINT_TOY_WORDS") != nullptr;   // debug: each part's node words
    for (uint32_t i = from; i < to + (flame != ~0u); i++) {
        const uint32_t k = i < to ? i : flame;
        if (print_words) {
            const uint32_t a = d.toy_nodes[k];
            fprintf(stderr, "toy part %x:", a);
            for (int w = 0; w < 10 && a + w < d.mem.culling_ram.size(); w++) fprintf(stderr, " %08x", d.mem.culling_ram[a + w]);
            fprintf(stderr, "\n");
        }
        dr.draw(&d.mem, d.toy_nodes[k], &d.toy_mats[size_t(k) * 12], salt, true);
    }
    if (car == 0) for (size_t i = i0; i < s.instances.size(); i++) s.instances[i].followed = true;
    static const bool print_size = getenv("M3_PRINT_TOY_SIZE") != nullptr;   // debug: each kind's extents in the car's axes (once)
    static uint32_t sized[8];
    if (print_size && c < 256 && !(sized[c / 32] >> (c % 32) & 1) && s.opaque.size() > o0) {
        sized[c / 32] |= 1u << (c % 32);
        const float (*m)[4] = base;
        float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
        for (size_t i = o0; i < s.opaque.size(); i++) {
            float q[3];
            for (int j = 0; j < 3; j++) q[j] = s.opaque[i].pos[j] / (coord[j][j] != 0 ? coord[j][j] : 1.0f) - m[3][j];
            for (int a = 0; a < 3; a++) {
                const float l2 = m[a][0] * m[a][0] + m[a][1] * m[a][1] + m[a][2] * m[a][2];
                const float v = (q[0] * m[a][0] + q[1] * m[a][1] + q[2] * m[a][2]) / l2;
                lo[a] = std::min(lo[a], v); hi[a] = std::max(hi[a], v);
            }
        }
        fprintf(stderr, "toy size: kind %zx x %.2f..%.2f y %.2f..%.2f z %.2f..%.2f\n", c, lo[0], hi[0], lo[1], hi[1], lo[2], hi[2]);
    }
}

} // namespace m3
