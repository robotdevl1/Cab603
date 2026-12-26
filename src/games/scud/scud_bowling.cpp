// SUPER BEGINNER's bowling pins (scud_bowling.h): our own rigid-body pins,
// a pinsetter, a ball a lap.
#include "scud_bowling.h"
#include "core/board/model3.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace m3::bowling {
namespace {
// the ten places (our measure of Scud's layout): rows 10 units apart along
// the lane (+z, the way the car comes), 3 units apart across, the head pin first
const float PLACE[10][2] = {
    {-132.0f, 130.0f},
    {-130.5f, 140.0f}, {-133.5f, 140.0f},
    {-129.0f, 150.0f}, {-132.0f, 150.0f}, {-135.0f, 150.0f},
    {-127.5f, 160.0f}, {-130.5f, 160.0f}, {-133.5f, 160.0f}, {-136.5f, 160.0f},
};
constexpr float DECK[2] = {-132.0f, 145.0f};   // the middle of the pins (x, z)
constexpr float FLOOR = 0.3f;      // a standing pin's foot: the deck's height
constexpr float HELD = 20.0f;      // a pin's foot in the pinsetter, above the deck
constexpr float DT = 1.0f / 57.5f; // a board frame
constexpr int SUB = 4;             // physics steps a frame
constexpr float GRAVITY = 40.0f;
// after a strike: Scud's six letters S T R I K E (their nodes in the pack's
// memories) hop in a row across the deck, twice their size; every other hop
// a turn (our dance, of the shape Scud's has: TECHNICAL 15). Scud faces
// them to its oval's other straight; ours face the car coming down the lane
// (from there lower x is to the right)
const uint32_t DANCER[6] = {0x37A56, 0x37A60, 0x37A4C, 0x379E8, 0x379FC, 0x379B6};   // S T R I K E
constexpr float DANCE_X0 = -126.0f, DANCE_DX = -3.0f, DANCE_Z = 150.0f, DANCE_Y = 5.0f, DANCE_HOP = 9.8f;
constexpr int DANCE_FRAMES = 1430, HOP_FRAMES = 55;   // units / s^2 (a 6-unit pin falls about as a real one looks)

// a pin's shape (ours, of about Scud's size): spheres on its long axis (local
// y from the foot) and a ring of small ones at the foot to stand on
struct Ball { float x, y, z, r; };
const Ball SHAPE[] = {
    {0, 1.8f, 0, 1.0f}, {0, 3.7f, 0, 1.2f}, {0, 5.1f, 0, 1.3f},
    {0.45f, 0.45f, 0, 0.45f}, {-0.45f, 0.45f, 0, 0.45f}, {0, 0.45f, 0.45f, 0.45f}, {0, 0.45f, -0.45f, 0.45f},
};
constexpr int NSHAPE = sizeof SHAPE / sizeof SHAPE[0];
constexpr float COM_Y = 2.6f;      // centre of mass above the foot
constexpr float MASS = 1.0f;
constexpr float I_SIDE = 4.0f, I_AXIS = 0.6f;   // moments about the centre: across, along the axis

// Daytona's player car (PE's player block): a row of spheres along its heading
constexpr uint32_t CAR = 0x501080;
constexpr uint32_t CAR_STRIDE = 0x1000, CARS = 40;   // Daytona's car blocks (40 on BEGINNER)
constexpr float CAR_R = 1.2f;      // each sphere's radius
constexpr float CAR_UP = 1.0f;     // above the car's origin (on the road)
constexpr float CAR_ALONG[3] = {-1.6f, 0.0f, 1.6f};

using V = float[3];
inline float dot(const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
inline void cross(const float* a, const float* b, float* o) {
    const float x = a[1] * b[2] - a[2] * b[1], y = a[2] * b[0] - a[0] * b[2], z = a[0] * b[1] - a[1] * b[0];
    o[0] = x; o[1] = y; o[2] = z;
}
float busf(const Model3& b, uint32_t a) {
    if (a + 4 > b.ram.size()) return 0;
    const uint8_t* p = &b.ram[a];
    const uint32_t v = (uint32_t(p[0]) << 24) | (p[1] << 16) | (p[2] << 8) | p[3];
    float f; std::memcpy(&f, &v, 4); return f;
}

// a pin's world point of a local one (row vectors: local x rot, then the foot)
void to_world(const Pin& p, const float* l, float* w) {
    for (int j = 0; j < 3; j++) w[j] = p.pos[j] + l[0] * p.rot[j] + l[1] * p.rot[3 + j] + l[2] * p.rot[6 + j];
}
void com_of(const Pin& p, float* c) { const float l[3] = {0, COM_Y, 0}; to_world(p, l, c); }

// the inverse inertia (world) times a vector: the pin's local frame, its moments
void inv_inertia(const Pin& p, const float* v, float* o) {
    float l[3];
    for (int i = 0; i < 3; i++) l[i] = p.rot[i * 3] * v[0] + p.rot[i * 3 + 1] * v[1] + p.rot[i * 3 + 2] * v[2];   // to local
    l[0] /= I_SIDE; l[1] /= I_AXIS; l[2] /= I_SIDE;
    for (int j = 0; j < 3; j++) o[j] = l[0] * p.rot[j] + l[1] * p.rot[3 + j] + l[2] * p.rot[6 + j];
}
// an impulse j at r (from the centre of mass)
void push(Pin& p, const float* r, const float* j) {
    for (int i = 0; i < 3; i++) p.vel[i] += j[i] / MASS;
    float t[3], dw[3];
    cross(r, j, t);
    inv_inertia(p, t, dw);
    for (int i = 0; i < 3; i++) p.spin[i] += dw[i];
}
// the point's velocity
void point_vel(const Pin& p, const float* r, float* v) {
    cross(p.spin, r, v);
    for (int i = 0; i < 3; i++) v[i] += p.vel[i];
}
// how hard it is to push along n at r: 1/m + n . ((I^-1 (r x n)) x r)
float resist(const Pin& p, const float* r, const float* n) {
    float a[3], b[3], c[3];
    cross(r, n, a);
    inv_inertia(p, a, b);
    cross(b, r, c);
    return 1.0f / MASS + dot(n, c);
}
// a contact at world point `at` with normal n (out of the other body) against
// a body moving at `other` (a car: not pushed back); e: bounce, mu: friction
void contact(Pin& p, const float* at, const float* n, const float* other, float e, float mu) {
    float c[3], r[3], v[3];
    com_of(p, c);
    for (int i = 0; i < 3; i++) r[i] = at[i] - c[i];
    point_vel(p, r, v);
    for (int i = 0; i < 3; i++) v[i] -= other[i];
    const float vn = dot(v, n);
    if (vn >= 0) return;
    const float jn = -(1 + e) * vn / resist(p, r, n);
    float j[3] = {n[0] * jn, n[1] * jn, n[2] * jn};
    float t[3] = {v[0] - n[0] * vn, v[1] - n[1] * vn, v[2] - n[2] * vn};   // sliding
    const float ts = std::sqrt(dot(t, t));
    if (ts > 1e-4f) {
        for (int i = 0; i < 3; i++) t[i] /= ts;
        const float jt = std::fmin(ts / resist(p, r, t), mu * jn);
        for (int i = 0; i < 3; i++) j[i] -= t[i] * jt;
    }
    push(p, r, j);
}
// keep the rotation a rotation (rows orthonormal)
void orthonormal(float* m) {
    float* y = m + 3; float* x = m; float* z = m + 6;
    float l = std::sqrt(dot(y, y)); for (int i = 0; i < 3; i++) y[i] /= l;
    cross(y, z, x); l = std::sqrt(dot(x, x)); for (int i = 0; i < 3; i++) x[i] /= l;
    cross(x, y, z);
}
// turn by the spin over h seconds, about the centre of mass
void turn(Pin& p, float h) {
    float c[3];
    com_of(p, c);
    for (int row = 0; row < 3; row++) {
        float d[3];
        cross(p.spin, &p.rot[row * 3], d);
        for (int i = 0; i < 3; i++) p.rot[row * 3 + i] += d[i] * h;
    }
    orthonormal(p.rot);
    // the foot follows: the centre of mass stays where it was
    for (int j = 0; j < 3; j++) p.pos[j] = c[j] - COM_Y * p.rot[3 + j];
}
} // namespace

void Game::reset() {
    set_pins(true);
    phase = UP;
    phase_at = 0;
    balls.clear();
    frame_ball = last_ball = last_left = 0;
    last_message = Hud::NONE;
    dance = -1;
    have_prev = false;
}

void Game::set_pins(bool all) {
    for (int i = 0; i < 10; i++) {
        Pin& p = pins[i];
        if (!all && !p.standing) { p.shown = false; continue; }
        p = Pin{};
        p.pos[0] = PLACE[i][0]; p.pos[1] = HELD; p.pos[2] = PLACE[i][1];
    }
}

bool Game::upright(int i) const {
    const Pin& p = pins[i];
    const float dx = p.pos[0] - PLACE[i][0], dz = p.pos[2] - PLACE[i][1];
    return p.shown && p.rot[4] > 0.85f && dx * dx + dz * dz < 2.0f * 2.0f;
}

void Game::step(const float car[3], const float car_vel[3], bool car_known) {
    float head[3] = {0, 0, 1};
    const float sp = std::sqrt(car_vel[0] * car_vel[0] + car_vel[2] * car_vel[2]);
    if (sp > 1.0f) { head[0] = car_vel[0] / sp; head[2] = car_vel[2] / sp; }
    const float h = DT / SUB;
    for (int s = 0; s < SUB; s++) {
        for (Pin& p : pins) {
            if (!p.shown) continue;
            // the car
            if (car_known)
                for (float a : CAR_ALONG) {
                    const float cc[3] = {car[0] + head[0] * a, car[1] + CAR_UP, car[2] + head[2] * a};
                    for (const Ball& b : SHAPE) {
                        float w[3];
                        to_world(p, &b.x, w);
                        float d[3] = {w[0] - cc[0], w[1] - cc[1], w[2] - cc[2]};
                        const float dist = std::sqrt(dot(d, d)), gap = b.r + CAR_R - dist;
                        if (gap <= 0 || dist < 1e-4f) continue;
                        for (int i = 0; i < 3; i++) d[i] /= dist;
                        d[1] = std::fmax(d[1], 0.15f);   // a car lifts what it hits a little: never into the floor
                        const float l = std::sqrt(dot(d, d)); for (int i = 0; i < 3; i++) d[i] /= l;
                        p.asleep = false;
                        float at[3] = {w[0] - d[0] * b.r, w[1] - d[1] * b.r, w[2] - d[2] * b.r};
                        contact(p, at, d, car_vel, 0.4f, 0.1f);
                        // arcade: a car sends a pin flying: at least 1.1x its speed along the hit, and up a little
                        const float want = 1.1f * dot(car_vel, d), have = dot(p.vel, d);
                        if (want > have) for (int i = 0; i < 3; i++) p.vel[i] += d[i] * (want - have);
                        p.vel[1] = std::fmax(p.vel[1], 0.12f * sp);
                        for (int i = 0; i < 3; i++) p.pos[i] += d[i] * gap;   // out of the car
                    }
                }
            if (p.asleep) continue;
            p.vel[1] -= GRAVITY * h;
            for (int i = 0; i < 3; i++) p.pos[i] += p.vel[i] * h;
            turn(p, h);
            // the floor (the deck: flat at FLOOR)
            float lowest = 0;
            for (const Ball& b : SHAPE) {
                float w[3];
                to_world(p, &b.x, w);
                const float pen = FLOOR - (w[1] - b.r);
                if (pen <= 0) continue;
                const float n[3] = {0, 1, 0}, still[3] = {0, 0, 0};
                const float at[3] = {w[0], w[1] - b.r, w[2]};
                contact(p, at, n, still, 0.2f, 0.5f);
                lowest = std::fmax(lowest, pen);
            }
            p.pos[1] += lowest;
            const float keep_v = lowest > 0 ? 0.995f : 0.999f, keep_w = lowest > 0 ? 0.98f : 0.995f;   // on the deck: rolling and sliding die down
            for (int i = 0; i < 3; i++) { p.vel[i] *= keep_v; p.spin[i] *= keep_w; }
        }
        // pin against pin (each pair once; both pushed)
        for (int a = 0; a < 10; a++)
            for (int b2 = a + 1; b2 < 10; b2++) {
                Pin& p = pins[a]; Pin& q = pins[b2];
                if (!p.shown || !q.shown || (p.asleep && q.asleep)) continue;
                const float dx = p.pos[0] - q.pos[0], dz = p.pos[2] - q.pos[2];
                if (dx * dx + dz * dz > 14.0f * 14.0f) continue;
                for (const Ball& sa : SHAPE)
                    for (const Ball& sb : SHAPE) {
                        if (sa.r < 0.9f || sb.r < 0.9f) continue;   // the foot rings: not between pins
                        float wa[3], wb[3];
                        to_world(p, &sa.x, wa); to_world(q, &sb.x, wb);
                        float d[3] = {wa[0] - wb[0], wa[1] - wb[1], wa[2] - wb[2]};
                        const float dist = std::sqrt(dot(d, d)), gap = sa.r + sb.r - dist;
                        if (gap <= 0 || dist < 1e-4f) continue;
                        for (int i = 0; i < 3; i++) d[i] /= dist;
                        p.asleep = q.asleep = false;
                        const float at[3] = {wb[0] + d[0] * sb.r, wb[1] + d[1] * sb.r, wb[2] + d[2] * sb.r};
                        // q's point velocity as "the other": then share the impulse half and half
                        float cq[3], rq[3], vq[3];
                        com_of(q, cq);
                        for (int i = 0; i < 3; i++) rq[i] = at[i] - cq[i];
                        point_vel(q, rq, vq);
                        const float v0[3] = {p.vel[0], p.vel[1], p.vel[2]};
                        contact(p, at, d, vq, 0.3f, 0.2f);
                        float j[3];
                        for (int i = 0; i < 3; i++) j[i] = -(p.vel[i] - v0[i]) * MASS * 0.5f;
                        for (int i = 0; i < 3; i++) p.vel[i] = v0[i] + (p.vel[i] - v0[i]) * 0.5f;
                        push(q, rq, j);
                        for (int i = 0; i < 3; i++) { p.pos[i] += d[i] * gap * 0.5f; q.pos[i] -= d[i] * gap * 0.5f; }
                    }
            }
    }
    // rest, or gone from the deck
    for (Pin& p : pins) {
        if (!p.shown || p.asleep) continue;
        if (p.pos[1] < FLOOR - 30.0f || std::fabs(p.pos[0] - DECK[0]) > 120.0f || std::fabs(p.pos[2] - DECK[1]) > 120.0f) { p.shown = false; continue; }
        const bool slow = dot(p.vel, p.vel) < 0.3f * 0.3f && dot(p.spin, p.spin) < 0.3f * 0.3f;
        p.still = slow ? p.still + 1 : 0;
        if (p.still > 30) { p.asleep = true; std::memset(p.vel, 0, sizeof p.vel); std::memset(p.spin, 0, sizeof p.spin); }
    }
}

void Game::frame(const Model3& b) {
    const float car[3] = {busf(b, CAR + 0x1C), busf(b, CAR + 0x20), busf(b, CAR + 0x24)};
    float vel[3] = {};
    bool known = have_prev;
    if (have_prev) {
        for (int i = 0; i < 3; i++) vel[i] = (car[i] - car_prev[i]) / DT;
        if (dot(vel, vel) > 300.0f * 300.0f) known = false;   // a jump (a restart): not a speed
    }
    std::memcpy(car_prev, car, sizeof car);
    have_prev = true;
    if (!known) std::memset(vel, 0, sizeof vel);

    // the pinsetter: lowers the pins as the car comes, takes them away after
    const float tx = DECK[0] - car[0], tz = DECK[1] - car[2];
    const float dist = std::sqrt(tx * tx + tz * tz);
    const bool coming = tx * vel[0] + tz * vel[2] > 0;
    const uint32_t t = ++phase_at;
    switch (phase) {
    case UP: {
        int now = 1;
        score_of(balls, &now);
        if (now <= 10 && known && coming && dist < 110.0f) { phase = LOWER; phase_at = 0; dance = -1; }   // (after ten frames: the game is over); the dancers go
        break;
    }
    case LOWER: {   // 30 frames down to the deck, then free
        const float k = std::fmin(1.0f, t / 30.0f);
        for (int i = 0; i < 10; i++) if (pins[i].shown && pins[i].asleep) pins[i].pos[1] = HELD + (FLOOR - HELD) * k * (2 - k);
        if (t >= 30) {
            phase = DOWN; phase_at = 0;
            if (getenv("M3_BOWLING_KNOCK"))   // debug: every pin kicked over (a strike, to see that path)
                for (Pin& p : pins) if (p.shown) { p.asleep = false; p.vel[2] = 30; p.vel[1] = 8; p.spin[0] = 6; }
        }
        break;
    }
    case DOWN:      // the car passes; the ball ends when it has gone and the pins are still (or after 6 s)
        if ((!coming && dist > 60.0f && t > 60) || t > 345) {
            bool moving = false;
            for (const Pin& p : pins) moving |= p.shown && !p.asleep;
            if (!moving || t > 345) {
                int down = 0, before = 0;
                for (int i = 0; i < 10; i++) { before += pins[i].standing; if (pins[i].standing && !upright(i)) down++; }
                for (int i = 0; i < 10; i++) pins[i].standing = pins[i].standing && upright(i);
                const bool first = frame_ball == 0;
                balls.push_back(down);
                last_ball = down;
                last_left = before - down;
                if (first && down == 10) dance = 0;   // a strike: the dance on the deck
                last_message = first && down == 10 ? Hud::STRIKE : !first && last_left == 0 ? Hud::SPARE
                             : down == 0 ? (first ? Hud::GUTTER : Hud::MISS) : Hud::LEFT;
                if (getenv("M3_PRINT_BOWLING")) fprintf(stderr, "bowling frame %llu: ball %zu, %d down, %d left\n", (unsigned long long)b.frame, balls.size(), down, last_left);
                phase = SHOW; phase_at = 0;
            }
        }
        break;
    case SHOW:      // 2 s to look, then up
        if (t > 115) { phase = LIFT; phase_at = 0; }
        break;
    case LIFT: {    // standing pins back up, the fallen swept away; a new frame: all ten set
        const float k = std::fmin(1.0f, t / 30.0f);
        for (int i = 0; i < 10; i++) {
            Pin& p = pins[i];
            if (!p.standing) { p.shown = false; continue; }
            p.asleep = true;
            p.pos[1] = FLOOR + (HELD - FLOOR) * k * k;
        }
        if (t >= 30) {
            int left = 0;
            for (const Pin& p : pins) left += p.standing;
            bool full = false;
            score_of(balls, nullptr, &full);
            frame_ball = full ? 0 : 1;
            (void)left;
            set_pins(full);
            phase = UP; phase_at = 0;
        }
        break;
    }
    }
    if (dance >= 0 && ++dance > DANCE_FRAMES) dance = -1;
    step(car, vel, known);
    static const int trace = getenv("M3_PRINT_BOWLING") ? atoi(getenv("M3_PRINT_BOWLING")) : 0;   // debug: 2+: every N frames
    if (trace > 1 && b.frame % trace == 0) {
        int awake = 0, up = 0;
        for (int i = 0; i < 10; i++) { awake += pins[i].shown && !pins[i].asleep; up += upright(i); }
        fprintf(stderr, "bowling f%llu: car %.1f %.1f %.1f v %.0f %.0f %.0f dist %.1f phase %d t %u, awake %d upright %d, pin0 %.1f %.1f %.1f v %.0f %.0f %.0f w %.1f %.1f %.1f\n", (unsigned long long)b.frame,
                car[0], car[1], car[2], vel[0], vel[1], vel[2], dist, int(phase), phase_at, awake, up, pins[0].pos[0], pins[0].pos[1], pins[0].pos[2], pins[0].vel[0], pins[0].vel[1], pins[0].vel[2], pins[0].spin[0], pins[0].spin[1], pins[0].spin[2]);
    }
}

void car_places(const Model3& b, std::vector<float>& out, std::vector<float>& last, uint32_t cars) {
    out.clear();
    std::vector<float> now;
    cars = std::min(cars, CARS);
    for (uint32_t n = 0; n < cars; n++)
        for (int j = 0; j < 3; j++) now.push_back(busf(b, CAR + n * CAR_STRIDE + 0x1C + 4 * j));
    if (last.size() != now.size()) last = now;
    for (uint32_t n = 0; n < cars; n++) {
        for (int j = 0; j < 3; j++) out.push_back(now[n * 3 + j]);
        for (int j = 0; j < 3; j++) out.push_back(last[n * 3 + j]);
    }
    last = now;
}

void car_ways(const Model3& b, std::vector<float>& out, uint32_t cars) {
    out.clear();
    cars = std::min(cars, CARS);
    for (uint32_t n = 0; n < cars; n++) {
        const uint32_t a = CAR + n * CAR_STRIDE;
        for (int j = 0; j < 3; j++) out.push_back(busf(b, a + 0x1C + 4 * j));
        auto angle = [&](uint32_t at) { return float(int16_t(b.ram[at] << 8 | b.ram[at + 1])) * (3.14159265f / 32768.0f); };
        const float pitch = angle(a + 0x28), yaw = angle(a + 0x2A);
        out.insert(out.end(), {-std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)});
    }
}

void car_lifts(const Model3& b, std::vector<float>& out, std::vector<float>& last, uint32_t cars) {
    out.clear();
    cars = std::min(cars, CARS);
    std::vector<float> now(cars);
    for (uint32_t n = 0; n < cars; n++) {
        const uint32_t a = CAR + n * CAR_STRIDE;
        const bool clip = a + 0x8E <= b.ram.size() && (b.ram[a + 0x8C] | b.ram[a + 0x8D]);
        now[n] = clip ? busf(b, a + 0x90) : 0.0f;
    }
    if (last.size() != now.size()) last = now;
    for (uint32_t n = 0; n < cars; n++) { out.push_back(now[n]); out.push_back(last[n]); }
    last = now;
}

void Game::objects(std::vector<Object>& out) const {
    if (dance >= 0) {
        const int hop = dance / HOP_FRAMES;
        const float u = float(dance % HOP_FRAMES) / HOP_FRAMES;   // through this hop, 0..1
        const float y = DANCE_Y + DANCE_HOP * 4 * u * (1 - u);   // a parabola: up and down
        const float yaw = hop % 2 ? 6.2831853f * u : 0.0f;   // facing the coming car (Scud turns them the other way); a turn every other hop
        const float c = 2 * std::cos(yaw), sn = 2 * std::sin(yaw);
        for (int k = 0; k < 6; k++) {
            Object o{DANCER[k], {c, 0, -sn, 0, 2, 0, sn, 0, c, DANCE_X0 + DANCE_DX * k, y, DANCE_Z}};
            out.push_back(o);
        }
    }
    for (const Pin& p : pins) {
        if (!p.shown) continue;
        Object o{PIN_NODE, {}};
        std::memcpy(o.m, p.rot, sizeof p.rot);
        std::memcpy(o.m + 9, p.pos, sizeof p.pos);
        out.push_back(o);
    }
}

int score_of(const std::vector<int>& balls, int* frame_now, bool* next_full) {
    // frames in turn: a strike (one ball, the next two added), a spare (two,
    // the next one added), else the two; the tenth takes its bonus balls itself
    int score = 0, f = 1;
    size_t i = 0;
    bool full = true;   // the next ball meets ten pins
    while (f <= 10 && i < balls.size()) {
        const int a = balls[i];
        if (a == 10) {
            if (f == 10) {   // the tenth: a strike, then two more balls
                const size_t have = balls.size() - i;
                score += 10 + (have > 1 ? balls[i + 1] : 0) + (have > 2 ? balls[i + 2] : 0);
                full = have == 1 || (have == 2 && balls[i + 1] == 10) || (have == 3);
                if (have >= 3) f = 11;
                i = balls.size();
                break;
            }
            score += 10 + (i + 1 < balls.size() ? balls[i + 1] : 0) + (i + 2 < balls.size() ? balls[i + 2] : 0);
            i += 1; f++;
            full = true;
            continue;
        }
        if (i + 1 >= balls.size()) { score += a; full = false; i++; break; }   // the frame's second ball to come
        const int b2 = balls[i + 1];
        if (a + b2 >= 10) {   // a spare
            if (f == 10) {
                const bool bonus = i + 2 < balls.size();
                score += 10 + (bonus ? balls[i + 2] : 0);
                full = true;
                if (bonus) f = 11;
                i = balls.size();
                break;
            }
            score += 10 + (i + 2 < balls.size() ? balls[i + 2] : 0);
        } else score += a + b2;
        i += 2; f++;
        full = true;
    }
    if (frame_now) *frame_now = f;
    if (next_full) *next_full = full;
    return score;
}

Hud Game::hud() const {
    Hud h;
    // shown as Scud shows its map: from the pins coming down as the car nears
    // until they are lifted after the ball (not on the rest of the lap)
    h.on = phase != UP;
    h.art = art;
    for (int i = 0; i < 10; i++)
        if (pins[i].standing && (phase == DOWN ? upright(i) : true) && pins[i].shown) h.standing |= uint16_t(1u << i);
    if (phase == SHOW) { h.message = last_message; h.value = last_left; h.age = int(phase_at); }
    h.score = score_of(balls, &h.frame);
    return h;
}

// ---- the overlay: our own 5x7 letters
namespace {
struct Glyph { char c; uint8_t rows[7]; };
const Glyph FONT[] = {
    {'0', {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}}, {'1', {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'2', {0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F}}, {'3', {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E}},
    {'4', {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}}, {'5', {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}},
    {'6', {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}}, {'7', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},
    {'8', {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}}, {'9', {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}},
    {'A', {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}}, {'B', {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}},
    {'C', {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}}, {'E', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}},
    {'F', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}}, {'G', {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}},
    {'I', {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}}, {'K', {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}},
    {'L', {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}}, {'M', {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}},
    {'N', {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}}, {'O', {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'P', {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}}, {'R', {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}},
    {'S', {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}}, {'T', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
    {'U', {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}}, {'W', {0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A}},
    {'!', {0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04}}, {' ', {0, 0, 0, 0, 0, 0, 0}},
};
const uint8_t* glyph(char c) {
    for (const Glyph& g : FONT) if (g.c == c) return g.rows;
    return FONT[sizeof FONT / sizeof FONT[0] - 1].rows;
}
// colours as the layers hold them (0xAABBGGRR)
constexpr uint32_t INK_YELLOW = 0xFF20D8FFu, INK_WHITE = 0xFFFFFFFFu, INK_RED = 0xFF2020E0u, INK_SHADE = 0xFF301010u, INK_DIM = 0xFF605050u;
void dot_at(uint32_t* rgba, int width, int x, int y, uint32_t c) {
    if (x >= 0 && x < width && y >= 0 && y < 384) rgba[size_t(y) * size_t(width) + size_t(x)] = c;
}
void box(uint32_t* rgba, int width, int x, int y, int w, int h, uint32_t c) {
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) dot_at(rgba, width, x + i, y + j, c);
}
// text at (x, y) in pixels of the layer, s: the scale (pixels a dot), with a shade below right
int text(uint32_t* rgba, int width, int x, int y, const char* t, int s, uint32_t ink) {
    const int x0 = x;
    for (int pass = 0; pass < 2; pass++) {
        x = x0;
        for (const char* q = t; *q; q++) {
            const uint8_t* g = glyph(*q);
            for (int r = 0; r < 7; r++)
                for (int b = 0; b < 5; b++)
                    if (g[r] >> (4 - b) & 1) box(rgba, width, x + b * s + (pass ? 0 : s / 2 + 1), y + r * s + (pass ? 0 : s / 2 + 1), s, s, pass ? ink : INK_SHADE);
            x += 6 * s;
        }
    }
    return x - x0;
}
int text_width(const char* t, int s) { return int(std::strlen(t)) * 6 * s - s; }

// the tank's hit counters where Scud draws them (tile layer 0, column 17,
// row 43 of the 496 x 384 picture), its own art; layout: DomePack::hit_art
constexpr int HIT_X = 17 * 8, HIT_Y = 43 * 8, HIT_W = 28 * 8, HIT_H = 32, HIT_DW = 16, HIT_DH = 24;
void draw_hits(const Hud& h, uint32_t* rgba, int width) {
    const std::vector<uint32_t>& a = *h.hit_art;
    if (a.size() != size_t(HIT_W) * HIT_H + 10 * HIT_DW * HIT_DH) return;
    const int x0 = (width - 496) / 2 + HIT_X;
    auto blit = [&](const uint32_t* src, int sw, int sh, int stride, int x, int y) {
        for (int j = 0; j < sh; j++)
            for (int i = 0; i < sw; i++)
                if (src[j * stride + i] && x + i >= 0 && x + i < width && y + j < 384) rgba[(y + j) * width + x + i] = src[j * stride + i];
    };
    blit(a.data(), HIT_W, HIT_H, HIT_W, x0, HIT_Y);
    for (int g = 0; g < 3; g++) {
        const int v = h.hits[g] > 99 ? 99 : h.hits[g];
        for (int n = 0; n < 2; n++) {
            const int d = n ? v % 10 : v / 10;
            blit(&a[size_t(HIT_W) * HIT_H + size_t(d) * HIT_DW * HIT_DH], HIT_DW, HIT_DH, HIT_DW, x0 + (g * 10 + 4 + n * 2) * 8, HIT_Y);
        }
    }
}
} // namespace

void draw_hud(const Hud& h, uint32_t* rgba, int width) {
    if (h.hits_on && h.hit_art) draw_hits(h, rgba, width);
    if (!h.on) return;
    // in the arcade's 496 columns (the middle of the layer), as the game's own
    // HUD: widescreen's spread then moves the pin map and score to the left
    // edge with the rest, and leaves the message (one piece across the middle)
    const int xoff = (width - 496) / 2;
    // the pin map, left: the head pin nearest the bowler (lowest)
    const int mx = xoff + 10, my = 196;   // the left middle: Daytona writes records ("MAX SPEED RECORD") bottom left
    static const int ROW[10] = {0, 1, 1, 2, 2, 2, 3, 3, 3, 3};
    static const int COL[10] = {0, -1, 1, -2, 0, 2, -3, -1, 1, 3};   // half steps across, + to the right as the car sees it (lower x)
    int col[10];
    for (int i = 0; i < 10; i++) col[i] = h.mirror ? -COL[i] : COL[i];
    const std::vector<uint32_t>* art = h.art.get();
    if (art && art->size() >= 2 && art->size() == 2 + size_t((*art)[0]) * (*art)[1] + 64) {
        // Scud's own: the lane picture, a pin tile over it for each pin
        // standing: the head pin in its 6th row, 5th column (tiles, from the
        // top left), each pin row a tile up, the pins two columns apart
        const int w = int((*art)[0]), hh = int((*art)[1]);
        auto blit = [&](const uint32_t* src, int sw, int sh, int x0, int y0) {
            for (int y = 0; y < sh; y++) {
                if (y0 + y < 0 || y0 + y >= 384) continue;
                for (int x = 0; x < sw; x++)
                    if (src[y * sw + x] && x0 + x >= 0 && x0 + x < width) rgba[(y0 + y) * width + x0 + x] = src[y * sw + x];
            }
        };
        blit(art->data() + 2, w, hh, mx - 2, my - 12);
        for (int i = 0; i < 10; i++)
            if (h.standing >> i & 1) blit(art->data() + 2 + size_t(w) * hh, 8, 8, mx - 2 + (4 + col[i]) * 8, my - 12 + (5 - ROW[i]) * 8);
    } else {
    box(rgba, width, mx - 2, my - 2, 52, 54, 0xC0200808u);
    for (int i = 0; i < 10; i++) {
        const int cx = mx + 24 + col[i] * 6, cy = my + 42 - ROW[i] * 12;
        const bool up = h.standing >> i & 1;
        box(rgba, width, cx - 3, cy - 4, 7, 9, up ? INK_WHITE : INK_DIM);
        if (up) box(rgba, width, cx - 3, cy - 2, 7, 2, INK_RED);   // the pin's stripe
    }
    }
    char line[32];
    std::snprintf(line, sizeof line, "FRAME %d", h.frame > 10 ? 10 : h.frame);
    const int tx = mx + (art ? 76 : 56);
    text(rgba, width, tx, my + 4, line, 2, INK_WHITE);
    std::snprintf(line, sizeof line, "SCORE %d", h.score);
    text(rgba, width, tx, my + 26, line, 2, INK_YELLOW);
    // after a ball: the word, flashing for its first second, in the middle
    if (h.message != Hud::NONE && (h.age > 57 || (h.age / 8) % 2 == 0)) {
        const char* w = h.message == Hud::STRIKE ? "STRIKE!" : h.message == Hud::SPARE ? "SPARE!" : h.message == Hud::GUTTER ? "GUTTER" : h.message == Hud::MISS ? "MISS" : nullptr;
        if (!w) { std::snprintf(line, sizeof line, h.value == 1 ? "%d PIN LEFT" : "%d PINS LEFT", h.value); w = line; }
        const int s = h.message == Hud::STRIKE || h.message == Hud::SPARE ? 5 : 3;
        const int tw = text_width(w, s), x = (width - tw) / 2;
        box(rgba, width, x - 8, 150 - 6, tw + 16, 7 * s + 12, 0x90200808u);   // a band: the words one piece
        text(rgba, width, x, 150, w, s, h.message == Hud::STRIKE ? INK_YELLOW : INK_WHITE);
    }
}

} // namespace m3::bowling
