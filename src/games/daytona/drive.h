// A test autopilot (cab603_headless --drive F, cab603 --drive F): player 1 steered
// along AI line 0 so a test races laps on its own.
#pragma once
#include "core/board/model3.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <vector>

namespace m3 {

// --drive: a test autopilot for laps without a player (stage 11 B: Scud's
// courses in Daytona 2). Steers player 1 (car block 0x501080) toward a point
// of AI line 0 ahead of its own (car +0x116 offset, +0x118 the line's base;
// TECHNICAL 15), its heading taken from its motion. Gas and brake stay the
// script's; only the wheel (analog 0) is set.
inline uint32_t drive_bus32(const m3::Model3& b, uint32_t a) {
    const uint8_t* p = nullptr;
    if (a + 4 <= b.ram.size()) p = &b.ram[a];
    else if (a >= 0xFF800000u && a - 0xFF800000u + 4 <= b.crom.size()) p = &b.crom[a - 0xFF800000u];
    return p ? (uint32_t(p[0]) << 24) | (p[1] << 16) | (p[2] << 8) | p[3] : 0;
}
inline float drive_busf(const m3::Model3& b, uint32_t a) { uint32_t v = drive_bus32(b, a); float f; memcpy(&f, &v, 4); return f; }
inline void drive(m3::Model3& b, bool report) {
    static float px = 0, pz = 0, hx = 0, hz = 1;
    static const float sign = getenv("M3_DRIVE_SIGN") ? float(atof(getenv("M3_DRIVE_SIGN"))) : 1.f;
    static const float gain = getenv("M3_DRIVE_GAIN") ? float(atof(getenv("M3_DRIVE_GAIN"))) : 160.f;
    // the player's car block and its line fields: Daytona 2's (0x501080, line +0x118, point +0x114, e1 at
    // 0x105FAC, 8 lines) or Scud Race's (0x181200, +0xF0, +0xFC, 0x104F2C, 4; TECHNICAL 15)
    const bool scud = b.cfg.set.rfind("scud", 0) == 0;
    // debug: M3_DRIVE_PUSH=F0-F1:A adds A to the player's speed +0x34 each frame
    // from F0 to F1 (the rocket's push tried; TECHNICAL 15 "The rocket's push in Daytona")
    if (static const char* push = getenv("M3_DRIVE_PUSH"); push) {
        static unsigned long long f0 = 0, f1 = 0; static float add = 0;
        static const bool ok = sscanf(push, "%llu-%llu:%f", &f0, &f1, &add) == 3;
        const uint32_t a = (scud ? 0x181200u : 0x501080u) + 0x34;
        if (ok && b.frame >= f0 && b.frame <= f1 && a + 4 <= b.ram.size()) {
            auto put = [&](uint32_t at, float v) { uint32_t u; memcpy(&u, &v, 4); for (int k = 0; k < 4; k++) b.ram[at + k] = uint8_t(u >> (24 - 8 * k)); };
            const float v = drive_busf(b, a);
            put(a, v + add);
            // the car's velocity (+0x78..+0x80; copied to its body +0xBCC +0x50 by 0x26C88): the speed's
            // source while car +0 bit 0x1000 is set (0x27150)
            if (!scud && v > 0.1f) for (uint32_t c = 0; c < 3; c++) put(a - 0x34 + 0x78 + 4 * c, drive_busf(b, a - 0x34 + 0x78 + 4 * c) * (v + add) / v);
        }
    }
    const uint32_t car = scud ? 0x181200 : 0x501080, line_at = scud ? 0xF0 : 0x118, point_at = scud ? 0xFC : 0x114;
    const uint32_t lines_at = scud ? 0x104F2C : 0x105FAC; const int nlines = scud ? 4 : 8;
    const float x = drive_busf(b, car + 0x1C), y = drive_busf(b, car + 0x20), z = drive_busf(b, car + 0x24);
    const float mx = x - px, mz = z - pz; px = x; pz = z;
    const float moved = std::sqrt(mx * mx + mz * mz);
    if (moved > 0.02f && moved < 20.f) { hx = mx / moved; hz = mz / moved; }
    const uint32_t base = drive_bus32(b, car + line_at), idx = (drive_bus32(b, car + point_at) & 0xffff) / 0x1C;
    // the line's point count: the (pointer, count) pair of e1 (0x105FAC) whose pointer is this line's
    uint32_t count = 0;
    const uint32_t e1 = drive_bus32(b, lines_at);
    for (int l = 0; l < nlines && e1; l++) if (drive_bus32(b, e1 + l * 8) == base) { count = drive_bus32(b, e1 + l * 8 + 4); break; }
    if (!count || count > 4096) count = 192;
    // the car's own point is not kept up while the game drives it (a pit lane): the nearest of the 80
    // points from it on, or of the whole line if that is still far
    uint32_t idx_use = idx;
    if (base) {
        auto d2 = [&](uint32_t k) { const float px_ = drive_busf(b, base + k * 0x1C) - x, pz_ = drive_busf(b, base + k * 0x1C + 8) - z; return px_ * px_ + pz_ * pz_; };
        float best = 1e30f;
        for (uint32_t j = 0; j < 80 && j < count; j++) { const uint32_t k = (idx + j) % count; if (d2(k) < best) { best = d2(k); idx_use = k; } }
        if (best > 60.f * 60.f)
            for (uint32_t k = 0; k < count; k++) if (d2(k) < best) { best = d2(k); idx_use = k; }
    }
    const float speed = moved * 60.f * 3.6f;   // km/h if a unit is a metre
    const float ahead = 20.f + moved * 25.f;
    float tx = x, tz = z;
    for (uint32_t k = 1; k < 40; k++) {
        const uint32_t pt = base + ((idx_use + k) % count) * 0x1C;
        tx = drive_busf(b, pt); tz = drive_busf(b, pt + 8);
        if ((tx - x) * (tx - x) + (tz - z) * (tz - z) >= ahead * ahead) break;
    }
    // M3_DRIVE_OFFSET=U: aim U units to the line's right (- left), to test leaving the road
    static const float off = getenv("M3_DRIVE_OFFSET") ? float(atof(getenv("M3_DRIVE_OFFSET"))) : 0.f;
    if (off != 0.f) {
        const uint32_t p0 = base + ((idx_use + 1) % count) * 0x1C, p1 = base + ((idx_use + 2) % count) * 0x1C;
        float lx = drive_busf(b, p1) - drive_busf(b, p0), lz = drive_busf(b, p1 + 8) - drive_busf(b, p0 + 8);
        const float ll = std::sqrt(lx * lx + lz * lz);
        if (ll > 0.01f) { tx += -lz / ll * off; tz += lx / ll * off; }
    }
    // M3_DRIVE_VIA=x,z;x,z;...: a detour (a pit lane): within 40 units of the first point the car aims
    // at each point in turn (the next within 10 units), then the line again; again once 150 units away
    // (M3_DRIVE_VIA_FROM=F: from frame F, e.g. after a rolling start, where the game drives)
    static std::vector<std::pair<float, float>> via = [] {
        std::vector<std::pair<float, float>> v; const char* e = getenv("M3_DRIVE_VIA"); float a, c; int n;
        while (e && sscanf(e, "%f,%f%n", &a, &c, &n) == 2) { v.push_back({a, c}); e += n; if (*e == ';') e++; else break; }
        return v;
    }();
    static int via_at = -1;
    static const uint64_t via_from = getenv("M3_DRIVE_VIA_FROM") ? strtoull(getenv("M3_DRIVE_VIA_FROM"), nullptr, 0) : 0;   // not before frame F
    if (!via.empty() && b.frame >= via_from) {
        auto dist = [&](int i) { return std::hypot(via[i].first - x, via[i].second - z); };
        if (via_at < 0 && dist(0) < 40.f) via_at = 0;
        while (via_at >= 0 && via_at < int(via.size()) && dist(via_at) < 10.f) via_at++;
        if (via_at >= int(via.size()) && dist(0) > 150.f && dist(int(via.size()) - 1) > 150.f) via_at = -1;
        if (via_at >= 0 && via_at < int(via.size())) { tx = via[via_at].first; tz = via[via_at].second; }
    }
    float dx = tx - x, dz = tz - z; const float d = std::sqrt(dx * dx + dz * dz);
    if (d > 0.01f) { dx /= d; dz /= d; }
    const float err = std::atan2(hx * dz - hz * dx, hx * dx + hz * dz);   // + : the target is to one side
    const int w = int(0x80 + sign * gain * err);
    b.inputs.analog[0] = uint8_t(std::clamp(w, 0, 255));
    // M3_DRIVE_LOG=FILE: "frame wheel" each frame (a steering timeline to replay elsewhere: core/tools/dev/vpad.py)
    static FILE* steer_log = getenv("M3_DRIVE_LOG") ? fopen(getenv("M3_DRIVE_LOG"), "w") : nullptr;
    if (steer_log) { fprintf(steer_log, "%llu %u\n", (unsigned long long)b.frame, b.inputs.analog[0]); fflush(steer_log); }
    if (report && getenv("M3_DRIVE_STATE"))
        printf("  car +0 %08x +4 %08x surf %08x %08x %08x %08x\n", drive_bus32(b, car), drive_bus32(b, car + 4), drive_bus32(b, car + 0x1A4), drive_bus32(b, car + 0x1A8), drive_bus32(b, car + 0x1B4), drive_bus32(b, car + 0x1B8));
    if (report && getenv("M3_DRIVE_STATE"))
        for (uint32_t k = 1; k < (getenv("M3_CARS") ? uint32_t(atoi(getenv("M3_CARS"))) : 8u); k++) { const uint32_t o = car + k * (getenv("M3_CAR_STRIDE") ? uint32_t(strtoul(getenv("M3_CAR_STRIDE"), nullptr, 0)) : 0x1000u); printf("   car %u (%.1f, %.1f, %.1f) +0 %08x +34 %.3f st %d aim %.1f,%.1f lim %u seg %u pt %u mode %u off %.2f tgt %.3f cap %.3f top %.3f yaw %d ang %d dmg %u\n", k, drive_busf(b, o + 0x1C), drive_busf(b, o + 0x20), drive_busf(b, o + 0x24), drive_bus32(b, o), drive_busf(b, o + 0x34), int(int16_t(drive_bus32(b, o + 0x88) & 0xffff)), drive_busf(b, o + 0x304), drive_busf(b, o + 0x308), drive_bus32(b, o + 0x338) >> 16, drive_bus32(b, o + 0x110) & 0xffff, (drive_bus32(b, o + 0x114) & 0xffff) / 0x1c, drive_bus32(b, o + 0x314) >> 16, drive_busf(b, o + 0x318), scud ? 0.f : drive_busf(b, drive_bus32(b, o + 0x118) + (drive_bus32(b, o + 0x114) & 0xffff) + 0xC), drive_busf(b, o + 0x44), drive_busf(b, o + 0x38), int(int16_t(drive_bus32(b, o + 0x28) & 0xffff)), int(int16_t(drive_bus32(b, o + 0x33C) >> 16)), scud ? 0u : drive_bus32(b, o + 0x350) & 0xffff); }
    if (report && getenv("M3_DRIVE_FORCES"))   // debug: the force terms of 0x2de48 (car +0x3c = (+0x184 * a + +0x188 * b - +0x16c) * k) for the player and car N
        for (uint32_t k : {0u, uint32_t(atoi(getenv("M3_DRIVE_FORCES")))}) { const uint32_t o = car + k * 0x1000u; printf("   forces %u y %.1f +34 %.3f +3c %.5f +16c %.4f +184 %.4f +188 %.4f +174 %.4f +178 %.4f +15c %u +2e0 %.3f\n", k, drive_busf(b, o + 0x20), drive_busf(b, o + 0x34), drive_busf(b, o + 0x3C), drive_busf(b, o + 0x16C), drive_busf(b, o + 0x184), drive_busf(b, o + 0x188), drive_busf(b, o + 0x174), drive_busf(b, o + 0x178), drive_bus32(b, o + 0x15C), drive_busf(b, o + 0x2E0)); }
    if (report && getenv("M3_DRIVE_SLIP")) {   // debug: the player's steer +0x8a, front / rear slip +0x18c / +0x18e and their aims +0x2b0 / +0x2b2 (bicycle model 0x2e084), bytes +4..+7
        auto h = [&](uint32_t a) { const uint32_t v = drive_bus32(b, a & ~3u); return int(int16_t((a & 2) ? (v & 0xffff) : (v >> 16))); };
        printf("   slip +4 %08x steer %d front %d rear %d aim %d %d +34 %.3f\n", drive_bus32(b, car + 4), h(car + 0x8A), h(car + 0x18C), h(car + 0x18E), h(car + 0x2B0), h(car + 0x2B2), drive_busf(b, car + 0x34));
    }
    if (report && getenv("M3_DRIVE_SPRINGS")) {   // debug: the player's springs (four wheel blocks from +0x368): the body's point +0xC08 and height +0x74 over the road's +0x20, its nose and roll off the road's plane in degrees (matrix +0xBE0, normal +0xCC0), each wheel's travel +0x44 (more = pressed in), force +0x60, flags
        printf("   springs seg %u body %.3f %.3f", drive_bus32(b, car + 0x110) & 0xffff, drive_busf(b, car + 0xC08) - y, drive_busf(b, car + 0x74) - y);
        float side = 0.f, nose = 0.f;
        for (uint32_t i = 0; i < 3; i++) { const float n = drive_busf(b, car + 0xCC0 + 4 * i); side += n * drive_busf(b, car + 0xBE0 + 4 * i); nose -= n * drive_busf(b, car + 0xBF8 + 4 * i); }
        printf(" nose %.1f roll %.1f", std::asin(std::clamp(nose, -1.f, 1.f)) * 57.29578f, std::asin(std::clamp(side, -1.f, 1.f)) * 57.29578f);
        for (uint32_t w = 0; w < 4; w++) { const uint32_t o = car + 0x368 + w * 0x200u; const uint64_t f = uint64_t(drive_bus32(b, o + 0x60)) << 32 | drive_bus32(b, o + 0x64); double d; memcpy(&d, &f, 8);
            printf(" | %.3f %.0f %x", drive_busf(b, o + 0x44), d, drive_bus32(b, o) & 0xff); }
        printf("\n");
    }
    if (report && getenv("M3_DRIVE_WHEELS")) {   // debug: car N's four wheels (x, y, z at +0x124 .. +0x150; y -0.1 = its road lookup failed)
        const uint32_t o = car + uint32_t(atoi(getenv("M3_DRIVE_WHEELS"))) * 0x1000u;
        printf("   wheels");
        for (uint32_t w = 0; w < 4; w++) printf(" (%.2f, %.2f, %.2f)", drive_busf(b, o + 0x124 + 12 * w), drive_busf(b, o + 0x128 + 12 * w), drive_busf(b, o + 0x12C + 12 * w));
        printf(" quads %08x %08x %08x %08x\n", drive_bus32(b, o + 0x1A4), drive_bus32(b, o + 0x1A8), drive_bus32(b, o + 0x1AC), drive_bus32(b, o + 0x1B0));
        // the wall touch (0x31A80): heading +0x48, +0xA6 added to it, the last wall quad +0x1EC, the hit's time +0xB7, flags +0
        printf("   wall +48 %04x +a6 %04x +1ec %u +b7 %u +0 %08x +2a %04x\n", drive_bus32(b, o + 0x48) >> 16, drive_bus32(b, o + 0xA4) & 0xffff,
               drive_bus32(b, o + 0x1EC), (drive_bus32(b, o + 0xB4) >> 0) & 0xff, drive_bus32(b, o), drive_bus32(b, o + 0x28) & 0xffff);
        // the body's wall (0x33504..0x33860, car +0xD0C): its normal, its corner; the body (+0xBCC): point +0x38, velocity +0x50
        printf("   body wall n (%.3f, %.3f) at (%.2f, %.2f) point (%.2f, %.2f) vel (%.3f, %.3f) quad %u\n", drive_busf(b, o + 0xD0C), drive_busf(b, o + 0xD14),
               drive_busf(b, o + 0xD24), drive_busf(b, o + 0xD2C), drive_busf(b, o + 0xBCC + 0x38), drive_busf(b, o + 0xBCC + 0x40),
               drive_busf(b, o + 0xBCC + 0x50), drive_busf(b, o + 0xBCC + 0x58), drive_bus32(b, 0x737AF0));
    }
    if (report)
        printf("drive %llu: (%.1f, %.2f, %.1f) %.0f km/h point %u/%u (line y %.1f) err %+.2f wheel %02x lap %u seg %u pit %u box %u dmg %u stage %u (%06x) time %u%s\n", (unsigned long long)b.frame, x, y, z, speed,
               idx, count, drive_busf(b, base + idx * 0x1C + 4), err, b.inputs.analog[0], scud ? 0 : drive_bus32(b, car + 0x98) & 0xffff,
               scud ? 0 : drive_bus32(b, car + 0x110) & 0xffff, scud ? 0 : (drive_bus32(b, car + 0xF4C) >> 16) & 0xff,
               scud ? 0 : drive_bus32(b, car + 0xF4C) >> 24, scud ? 0 : drive_bus32(b, car + 0x350) & 0xffff,   // damage points +0x352, stage +0xC8 (TECHNICAL 15)
               scud ? 0 : drive_bus32(b, car + 0xC8) >> 24, scud ? 0 : drive_bus32(b, 0x19814C) & 0xffffff,   // the player's damage bytes 0x19814D-F (stage from them, 0x41918)
               drive_bus32(b, scud ? 0x104010 : 0x105010),   // the race's frames left (TECHNICAL 15 "Checkpoints and time")
               via_at >= 0 && via_at < int(via.size()) ? " via" : "");
}

}  // namespace m3
