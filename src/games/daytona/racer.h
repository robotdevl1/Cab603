// A racing driver for player 1 (--race F): laps worth watching, for videos and
// demonstrations. --drive (drive.h) stays the plain test autopilot, which the
// recorded regression races use. TECHNICAL 15 "A racing driver".
//
// From the course's own road edges (a quad a segment) it makes a line of least
// curvature, the speed each point allows and where to brake for it; each frame
// it picks the lane beside the cars ahead that costs least, and steers for a
// point ahead in it. It sets the wheel, the gas and the brake, nothing else.
#pragma once
#include "race_log.h"

namespace m3 {

class Racer {
public:
    void drive(m3::Model3& b) {
        const CourseTables t = course_tables(b);
        if (!t.quads || t.segments < 20 || t.segments > 4096 || !drive_bus32(b, CAR + 0x118)) return;
        if (b.ram[0x500337] != 9) return;   // not over the car and AT / MT selects: the wheel there picks MANUAL
        if (t.quads != quads_ || t.segments != n_) learn(b, t);
        const Place me = place(b, CAR);
        const float vx = drive_busf(b, CAR + 0x1C) - px_, vz = drive_busf(b, CAR + 0x24) - pz_, v = std::hypot(vx, vz);
        px_ += vx, pz_ += vz;
        if (v > 0.02f && v < 20.f) hx_ = vx / v, hz_ = vz / v;
        const float speed = drive_busf(b, CAR + 0x34);

        // the lane: across_ is how far right of the racing line to run
        float slow = 99.f;
        const float want = lane(b, me, speed, slow);
        const float step = 0.05f + 0.06f * std::min(speed, 1.5f);   // units across a frame
        across_ += std::clamp(want - across_, -step, step);

        const float ahead = AHEAD + AHEAD_V * speed;
        const float s = me.s + ahead;
        const Cut c = cut(s);
        float lo = MARGIN, hi = c.width - MARGIN;
        for (uint32_t k = 1; k < 40; k++) {   // a car alongside: no nearer to it than BESIDE, whatever the line does
            const uint32_t car = CAR + k * 0x1000u;
            if (!drive_bus32(b, car + 0x118)) continue;
            const Place o = place(b, car);
            const float gap = std::fmod(o.s - me.s + 1.5f * length_, length_) - 0.5f * length_;
            if (gap < -9.f || gap > 11.f || std::fabs(o.u - me.u) > 10.f || std::fabs(o.u - me.u) < 1.f) continue;
            if (o.u > me.u) hi = std::min(hi, o.u - BESIDE); else lo = std::max(lo, o.u + BESIDE);
        }
        lo = std::max(lo, 2.5f), hi = std::min(hi, c.width - 2.5f);
        const float u = lo > hi ? (lo + hi) / 2 : std::clamp(c.line + across_, lo, hi);
        across_ = u - c.line;
        const float dx = c.ax + c.rx * u - px_, dz = c.az + c.rz * u - pz_;
        const float err = std::atan2(hx_ * dz - hz_ * dx, hx_ * dx + hz_ * dz);
        // the wheel the bend itself needs (sideways force = speed^2 x curvature goes with the wheel, to
        // about 50 of 127: measured), and what is off that corrected; past LOCK it only scrubs
        const Bend bend = bend_at(me.s + speed * 8.f, across_);
        const float wheel = FORCE * speed * speed * bend.k + GAIN * (err - bend.k * ahead / 2);
        b.inputs.analog[0] = uint8_t(std::clamp(int(128.5f + std::clamp(wheel, -LOCK, LOCK)), 0, 255));

        float aim = std::min(allowed(me.s + speed * 4.f, across_), slow);
        if (std::fabs(wheel) > LOCK * 1.25f && speed > 0.8f) aim = std::min(aim, speed - 0.01f);   // running wide: lift
        b.inputs.analog[1] = speed > aim ? 0x00 : 0xFF;
        b.inputs.analog[2] = speed > aim + 0.06f ? 0xFF : 0x00;
    }

private:
    static constexpr uint32_t CAR = 0x501080;
    static float knob(const char* name, float def) { const char* e = getenv(name); return e ? float(atof(e)) : def; }
    const float MARGIN = knob("M3_RACE_MARGIN", 4.5f), GRIP = knob("M3_RACE_GRIP", 0.0125f), BANK = knob("M3_RACE_BANK", 0.02f), FORCE = knob("M3_RACE_FORCE", 3400.f), BRAKE = knob("M3_RACE_BRAKE", 0.006f);
    const float AHEAD = knob("M3_RACE_AHEAD", 10.f), AHEAD_V = knob("M3_RACE_AHEAD_V", 14.f), GAIN = knob("M3_RACE_GAIN", 200.f), LOCK = knob("M3_RACE_LOCK", 64.f);
    const float ROOM = knob("M3_RACE_ROOM", 6.0f), BESIDE = knob("M3_RACE_BESIDE", 4.5f);   // between two cars' middles, side by side

    struct Node { float ax, az, rx, rz, width, u, s, slope; };   // the left edge, the unit vector across, the line's place on it
    struct Cut { float ax, az, rx, rz, width, line, slope; };
    struct Place { float s = 0, u = 0; };
    std::vector<Node> at_;
    uint32_t quads_ = 0, n_ = 0;
    float length_ = 0, px_ = 0, pz_ = 0, hx_ = 0, hz_ = 1, across_ = 0;

    void learn(const m3::Model3& b, const CourseTables& t) {
        quads_ = t.quads, n_ = t.segments;
        at_.assign(n_, {});
        for (uint32_t i = 0; i < n_; i++) {
            const uint32_t q = t.quads + i * 0x40;
            Node& a = at_[i];
            a.ax = drive_busf(b, q), a.az = drive_busf(b, q + 8);
            const float dx = drive_busf(b, q + 0xC) - a.ax, dz = drive_busf(b, q + 0x14) - a.az;
            a.width = std::max(std::hypot(dx, dz), 0.1f);
            a.rx = dx / a.width, a.rz = dz / a.width;
            a.u = a.width / 2;
            a.slope = (drive_busf(b, q + 0x10) - drive_busf(b, q + 4)) / a.width;
        }
        const int n = int(n_);
        auto X = [&](int i) { const Node& a = at_[(i + 2 * n) % n]; return a.ax + a.rx * a.u; };
        auto Z = [&](int i) { const Node& a = at_[(i + 2 * n) % n]; return a.az + a.rz * a.u; };
        // least bending: each point to where its two neighbours either side would put it, kept off the edges
        for (int pass = 0; pass < 3000; pass++)
            for (int i = 0; i < n; i++) {
                Node& a = at_[i];
                const float x = (4 * (X(i - 1) + X(i + 1)) - X(i - 2) - X(i + 2)) / 6, z = (4 * (Z(i - 1) + Z(i + 1)) - Z(i - 2) - Z(i + 2)) / 6;
                const float u = (x - a.ax) * a.rx + (z - a.az) * a.rz;
                const float m = std::min(MARGIN, a.width * 0.4f);
                a.u = std::clamp(a.u + 0.8f * (u - a.u), m, a.width - m);
            }
        length_ = 0;
        std::vector<float> gap(n);
        for (int i = 0; i < n; i++) {
            at_[i].s = length_;
            const Node &a = at_[i], &c = at_[(i + 1) % n];
            gap[i] = std::max(0.1f, std::hypot(c.ax + c.rx * c.width / 2 - a.ax - a.rx * a.width / 2, c.az + c.rz * c.width / 2 - a.az - a.rz * a.width / 2));
            length_ += gap[i];
        }
        across_ = 0;
    }

    Cut cut(float s) const {
        s = std::fmod(s, length_); if (s < 0) s += length_;
        size_t i = size_t(std::upper_bound(at_.begin(), at_.end(), s, [](float v, const Node& a) { return v < a.s; }) - at_.begin()) - 1;
        const Node &a = at_[i], &c = at_[(i + 1) % at_.size()];
        const float end = i + 1 < at_.size() ? c.s : length_, f = std::clamp((s - a.s) / std::max(end - a.s, 0.01f), 0.f, 1.f);
        auto mix = [f](float p, float q) { return p + (q - p) * f; };
        Cut r{mix(a.ax, c.ax), mix(a.az, c.az), mix(a.rx, c.rx), mix(a.rz, c.rz), mix(a.width, c.width), mix(a.u, c.u), mix(a.slope, c.slope)};
        const float l = std::max(std::hypot(r.rx, r.rz), 0.01f); r.rx /= l, r.rz /= l;
        return r;
    }

    // the bend at s in the lane `across` of the line: its curvature (+ to the right) and how much the road leans into it
    struct Bend { float k = 0, help = 0; };
    Bend bend_at(float s, float across) const {
        constexpr float SPAN = 24.f;
        auto at = [&](float q, float* slope = nullptr, float* rx = nullptr, float* rz = nullptr) {
            const Cut c = cut(q); const float m = std::min(MARGIN, c.width * 0.4f), u = std::clamp(c.line + across, m, c.width - m);
            if (slope) *slope = c.slope, *rx = c.rx, *rz = c.rz;
            return std::pair<float, float>(c.ax + c.rx * u, c.az + c.rz * u);
        };
        Bend b; float slope, rx, rz;
        const auto p = at(s - SPAN), q = at(s, &slope, &rx, &rz), r = at(s + SPAN);
        const float ux = q.first - p.first, uz = q.second - p.second, wx = r.first - q.first, wz = r.second - q.second;
        const float len = (std::hypot(ux, uz) + std::hypot(wx, wz)) / 2;
        if (len > 3 * SPAN) return b;   // where the table does not join (EXPERT's last segment)
        b.k = std::atan2(ux * wz - uz * wx, ux * wx + uz * wz) / std::max(len, 1.f);
        const float side = (ux + wx) * rz - (uz + wz) * rx > 0 ? 1.f : -1.f;   // + : across runs to the right
        b.help = -slope * side * (b.k > 0 ? 1.f : -1.f);
        return b;
    }

    // the speed to have at s: what each bend of the next stretch allows in the lane `across` of the
    // line (grip = speed^2 x curvature), and braking for it from here
    float allowed(float s, float across) const {
        float v = 9.f;
        for (float d = 0; d < 200.f; d += 8.f) {
            const Bend q = bend_at(s + d, across);
            v = std::min(v, std::sqrt(std::max(GRIP + BANK * q.help, 0.004f) / std::max(std::fabs(q.k), 1e-5f) + 2 * BRAKE * d));
        }
        return std::max(v, 0.4f);
    }

    // a car's place: along the course from its segment (+0x112), and across from the left edge
    Place place(const m3::Model3& b, uint32_t car) const {
        const uint32_t i = std::min((drive_bus32(b, car + 0x110) & 0xFFFF), n_ - 1);
        const float x = drive_busf(b, car + 0x1C), z = drive_busf(b, car + 0x24);
        const Node &a = at_[i], &c = at_[(i + 1) % n_];
        const float ox = a.ax + a.rx * a.width / 2, oz = a.az + a.rz * a.width / 2, dx = c.ax + c.rx * c.width / 2 - ox, dz = c.az + c.rz * c.width / 2 - oz;
        const float l = std::max(std::hypot(dx, dz), 0.1f);
        Place p; p.s = a.s + std::clamp(((x - ox) * dx + (z - oz) * dz) / l, -l, 2 * l);
        const Cut k = cut(p.s);
        p.u = (x - k.ax) * k.rx + (z - k.az) * k.rz;
        return p;
    }

    // where to run, right of the racing line (+) or left: the cheapest of the lanes over the next
    // stretch; `slow` the speed to hold when every lane is taken
    float lane(const m3::Model3& b, const Place& me, float speed, float& slow) const {
        struct Other { float gap, u, line, meet, speed, frames; };
        std::vector<Other> near;
        for (uint32_t k = 1; k < 40; k++) {
            const uint32_t car = CAR + k * 0x1000u;
            if (!drive_bus32(b, car + 0x118)) continue;
            const Place o = place(b, car);
            float gap = std::fmod(o.s - me.s + 1.5f * length_, length_) - 0.5f * length_;
            const float v = drive_busf(b, car + 0x34), closing = speed - v;
            if (gap < -9.f || gap > 90.f) continue;
            const float frames = gap < 9.f ? 0.f : closing > 0.01f ? (gap - 9.f) / closing : 1e6f;
            if (frames > 150.f) continue;   // not caught within 2.6 s
            const Cut meet = cut(o.s + v * std::min(frames, 150.f));
            near.push_back({gap, o.u, meet.line, meet.width, v, frames});
        }
        if (near.empty()) return 0.f;
        const Cut here = cut(me.s);
        const float now = me.u - here.line;
        float best = 1e9f, pick = 0.f; const Other* blocked = nullptr;
        for (float a = -20.f; a <= 20.f; a += 1.f) {
            float cost = 0.12f * std::fabs(a) + 0.10f * std::fabs(a - now) + 0.25f * std::fabs(a - across_);
            const Other* hit = nullptr;
            for (const Other& o : near) {
                const float u = o.line + a;
                if (u < MARGIN - 1.5f || u > o.meet - MARGIN + 1.5f) { cost += 30.f; continue; }
                const float side = std::fabs(u - o.u);
                if (side < ROOM) { cost += (ROOM - side) * (o.frames < 60.f ? 6.f : 3.f); if (side < 3.5f && (!hit || o.gap < hit->gap)) hit = &o; }
                // a car alongside or just ahead between here and there
                if (o.gap < 14.f && (o.u - me.u) * (u - o.u) > 0 && std::fabs(o.u - me.u) > 1.f) cost += 25.f;
            }
            if (cost < best) best = cost, pick = a, blocked = hit;
        }
        // still in someone's way: no faster than they are until the lanes part
        for (const Other& o : near)
            if (o.gap > 0.f && o.gap < 9.f + 25.f * std::max(0.f, speed - o.speed) + 5.f && std::fabs(o.u - me.u) < 4.2f && (o.gap < 13.f || std::fabs(o.u - (cut(me.s).line + pick)) < 4.2f)) slow = std::min(slow, o.speed + (o.gap > 11.f ? 0.02f : -0.03f));
        (void)blocked;
        return pick;
    }
};

inline void race(m3::Model3& b) { static Racer r; r.drive(b); }

}  // namespace m3
