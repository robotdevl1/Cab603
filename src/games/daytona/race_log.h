// The player's race, a line a frame, to judge a driver by (M3_RACE_LOG=FILE;
// tools/dev/race_report.py reads it): wall scrapes, hits, contacts. And the
// course's tables as text (M3_RACE_DUMP=FILE): its AI lines and road edges.
// Daytona's program only, its own courses or a grafted one. TECHNICAL 15 "A racing driver".
#pragma once
#include "drive.h"

namespace m3 {

struct CourseTables {
    uint32_t line = 0, lines = 0, points = 0, quads = 0, segments = 0;
};
inline CourseTables course_tables(const m3::Model3& b) {
    CourseTables t;
    t.lines = drive_bus32(b, 0x105FAC);
    t.quads = drive_bus32(b, 0x105FE0);
    t.segments = drive_bus32(b, 0x105FB4);
    if (t.lines) { t.line = drive_bus32(b, t.lines); t.points = drive_bus32(b, t.lines + 4); }
    return t;
}

inline void race_log(const m3::Model3& b) {
    static FILE* f = getenv("M3_RACE_LOG") ? fopen(getenv("M3_RACE_LOG"), "w") : nullptr;
    static const char* dump = getenv("M3_RACE_DUMP");
    static bool dumped = false;
    if (!f && !dump) return;
    if (drive_bus32(b, 0x501080 + 0x118) == 0) return;   // no race yet
    if (dump && !dumped && b.frame > 3600) {
        dumped = true;
        if (FILE* o = fopen(dump, "w")) {
            const CourseTables t = course_tables(b);
            for (uint32_t l = 0; l < 8; l++) {
                const uint32_t p = drive_bus32(b, t.lines + l * 8), n = drive_bus32(b, t.lines + l * 8 + 4);
                for (uint32_t k = 0; k < n && n < 4096; k++)
                    fprintf(o, "L %u %u %.3f %.3f %.3f %.4f\n", l, k, drive_busf(b, p + k * 0x1C), drive_busf(b, p + k * 0x1C + 4), drive_busf(b, p + k * 0x1C + 8), drive_busf(b, p + k * 0x1C + 12));
            }
            for (uint32_t s = 0; s < t.segments && s < 4096; s++) {
                fprintf(o, "Q 0 %u", s);
                for (uint32_t at : {0u, 0xCu, 0x18u, 0x24u}) for (uint32_t c = 0; c < 3; c++) fprintf(o, " %.3f", drive_busf(b, t.quads + s * 0x40 + at + c * 4));
                fprintf(o, "\n");
            }
            fclose(o);
        }
    }
    if (!f) return;
    // columns: frame x y z speed segment lap edge_a edge_b flags +8c(byte) +b7(byte) damage wheel gas brake nearest-car(distance) its along, across, drag +16c, +332, +20a, places gained
    const uint32_t car = 0x501080;
    const float x = drive_busf(b, car + 0x1C), y = drive_busf(b, car + 0x20), z = drive_busf(b, car + 0x24);
    const float vx = drive_busf(b, car + 0x78), vz = drive_busf(b, car + 0x80), v = std::hypot(vx, vz);
    static int gained = 0; static float gap_was[40] = {};   // places: cars passed less cars that passed
    const float segs = float(std::max(drive_bus32(b, 0x105FB4), 1u));
    float best = 1e9f, along = 0, across = 0;
    for (uint32_t k = 1; k < 40; k++) {
        const uint32_t o = car + k * 0x1000u;
        if (!drive_bus32(b, o + 0x118)) continue;
        float gap = float(drive_bus32(b, o + 0x110) & 0xFFFF) - float(drive_bus32(b, car + 0x110) & 0xFFFF);
        gap -= segs * std::round(gap / segs);
        if (gap != 0 && std::fabs(gap) < 20) { if (gap_was[k] * gap < 0) gained += gap < 0 ? 1 : -1; gap_was[k] = gap; } else if (gap != 0) gap_was[k] = 0;
        const float dx = drive_busf(b, o + 0x1C) - x, dz = drive_busf(b, o + 0x24) - z, d = std::hypot(dx, dz);
        if (d < best && std::fabs(drive_busf(b, o + 0x20) - y) < 6.f) { best = d; if (v > 0.05f) { along = (dx * vx + dz * vz) / v; across = (-dx * vz + dz * vx) / v; } }
    }
    fprintf(f, "%llu %.2f %.2f %.2f %.4f %u %u %.2f %.2f %08x %u %u %u %u %u %u %.2f %.2f %.2f %.1f %u %u %d\n", (unsigned long long)b.frame, x, y, z, drive_busf(b, car + 0x34),
            drive_bus32(b, car + 0x110) & 0xFFFF, b.ram[car + 0x99], drive_busf(b, car + 0x1C0), drive_busf(b, car + 0x1C4), drive_bus32(b, car), b.ram[car + 0x8C], b.ram[car + 0xB7],
            (unsigned(b.ram[car + 0x352]) << 8) | b.ram[car + 0x353], b.inputs.analog[0], b.inputs.analog[1], b.inputs.analog[2], best, along, across,
            drive_busf(b, car + 0x16C), drive_bus32(b, car + 0x330) & 0xFFFF, drive_bus32(b, car + 0x208) & 0xFFFF, gained);
}
}
