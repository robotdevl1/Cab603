// Changes we make to Daytona USA 2's program as it is loaded (our code,
// TECHNICAL.md 10b). Each is one instruction or number of ours put at a place the
// program's map names, and only when the word there is the one expected
// (a generic PowerPC instruction, written from its fields here, or a
// number the program's own rule goes by), so a different program is left alone.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace m3 {

namespace d2patch {
// big-endian words in the program ROM image (the boot copies CROM from
// 0x600000 to RAM address 0)
inline uint32_t word(const std::vector<uint8_t>& rom, uint32_t off) {
    return uint32_t(rom[off]) << 24 | uint32_t(rom[off + 1]) << 16 | uint32_t(rom[off + 2]) << 8 | rom[off + 3];
}
inline void put(std::vector<uint8_t>& rom, uint32_t off, uint32_t w) {
    rom[off] = uint8_t(w >> 24); rom[off + 1] = uint8_t(w >> 16); rom[off + 2] = uint8_t(w >> 8); rom[off + 3] = uint8_t(w);
}
// bc BO=4 (branch if false), BI=2 (cr0 eq): "bne" by d bytes
constexpr uint32_t bne(int d) { return 0x40820000u | (uint32_t(d) & 0xfffc); }
constexpr uint32_t NOP = 0x60000000u;   // ori 0,0,0
}

// VOCAL (Mitsuyoshi or Dennis, the record's +27) counts in every country:
// the program takes Mitsuyoshi's voices (0x199A4: table 0xBE478 in place of
// 0xBE474) and music (0x500D4: a flag) only when COUNTRY (+12) is JAPAN as
// well; outside Japan it is always Dennis. The "COUNTRY is not Japan" branch
// of each is made a no-op. dayto2pe only. Returns how many were made.
inline int d2_patch_vocal_any_country(const std::string& set, std::vector<uint8_t>& crom) {
    if (set != "dayto2pe") return 0;
    struct P { uint32_t ram; uint32_t was; };
    static const P ps[] = {{0x199d0, d2patch::bne(16)}, {0x50108, d2patch::bne(12)}};
    int n = 0;
    for (const P& p : ps) {
        uint32_t off = 0x600000 + p.ram;
        if (off + 4 > crom.size()) continue;
        uint32_t w = d2patch::word(crom, off);
        if (w == d2patch::NOP) { n++; continue; }
        if (w != p.was) { fprintf(stderr, "patch at %06x: not the expected branch, left alone\n", p.ram); continue; }
        d2patch::put(crom, off, d2patch::NOP);
        n++;
    }
    return n;
}

// Cars far off are drawn, and with their full model (TECHNICAL 10b "The far cars' models"). The
// program gives each AI car a level (car +0x108): 0, not drawn, if its segment's row of the course's
// visibility table lacks the camera's section, else by distance: 4 to 40 units, 3 to 80, 2 to 160, 1,
// a flat box of 16 polygons, to 240, 0 beyond. Then it takes levels off the farthest until all cars
// cost at most 3000 polygons. Sized for the arcade board, and seen as cars changing colour far away
// or appearing half way round a corner. Now: 4 to 240 where the table shows the car, 1 for every
// other one ahead up to `reach`, a total that is never met; the two drawing routines take every level
// as 4; and the one reader for which 0 means "out of sight" (0x55AB0) takes 1 as well, so to the
// program the same cars are out of sight as before.
// All of it or nothing. Returns how many of the words are ours (FAR_CARS_WORDS).
constexpr int FAR_CARS_WORDS = 18;
constexpr float FAR_CARS_REACH = 800;   // PE's courses: no car ahead is further (560 at most seen on BEGINNER)
inline int d2_patch_far_cars(const std::string& set, std::vector<uint8_t>& crom, float reach = FAR_CARS_REACH) {
    const bool pe = set == "dayto2pe";
    if (!pe && set != "daytona2") return 0;
    auto f = [](float v) { uint32_t u; memcpy(&u, &v, 4); return u; };
    auto cmpi = [](uint32_t cr, uint32_t ra, uint32_t v) { return 0x2C000000u | cr << 23 | ra << 16 | v; };
    constexpr uint32_t LI_R18_4 = 0x3A400004u;                     // addi r18,0,4
    constexpr uint32_t LBZ_R18_LEVEL = 0x8A5F0108u;                // lbz r18,0x108(r31)
    const uint32_t steps = pe ? 0xC50D8 : 0xB378C, most = pe ? 0xC5100 : 0xB37A0;   // four floats, nearest first (the first two no longer read); five words, by course
    const uint32_t level = pe ? 0x429A8 : 0x41F84;                 // the level's own code, after the table's answer (cr0 eq: hidden)
    const uint32_t draw = pe ? 0x41CFC : 0x415A4, draw2 = pe ? 0x42288 : 0x41A30, sight = pe ? 0x55AB4 : 0x5CABC;
    const struct { uint32_t ram, was, now; } ps[] = {
        {steps + 8, f(160), f(240)}, {steps + 12, f(240), f(reach)},
        {most, 3000, 30000}, {most + 4, 3000, 30000}, {most + 8, 3000, 30000}, {most + 12, 3000, 30000}, {most + 16, 3000, 30000},
        {level, 0x41820048, 0x4C800000},                           // "hidden: level 0" -> mcrf cr1,cr0: kept for below
        // r22 is 1 here (ahead, within reach); in place of the three steps: hidden or past 240, stay 1; else 4
        {level + 0x24, 0xFC127000, 0x41860024},                    // beq cr1,store
        {level + 0x28, 0x40800020, 0xFC127000},                    // fcmpu f18,f14 (240)
        {level + 0x2C, 0x3AD60001, 0x4080001C},                    // bge store
        {level + 0x30, 0xFC127800, 0x3AC00004},                    // li r22,4
        {level + 0x34, 0x40800014, 0x48000014},                    // b store
        // after "level 0: not drawn": level = 4 and the two comparisons moved down one, over one whose result nobody reads
        {draw, cmpi(4, 18, 4), LI_R18_4}, {draw + 4, cmpi(3, 18, 3), cmpi(4, 18, 4)}, {draw + 8, cmpi(2, 18, 2), cmpi(3, 18, 3)},
        {draw2, LBZ_R18_LEVEL, LI_R18_4},                          // a part of the same, reached only for a car drawn
        {sight, cmpi(0, 8, 0), cmpi(0, 8, 1)},
    };
    constexpr int n = FAR_CARS_WORDS;
    static_assert(sizeof ps / sizeof ps[0] == n);
    int is_was = 0, is_now = 0;
    for (const auto& p : ps) {
        if (0x600000 + p.ram + 4 > crom.size()) return 0;
        const uint32_t w = d2patch::word(crom, 0x600000 + p.ram);
        is_was += w == p.was; is_now += w == p.now;
    }
    if (is_now == n) return n;
    if (is_was != n) { fprintf(stderr, "patch at %06x: not the expected words, left alone\n", steps); return 0; }
    for (const auto& p : ps) d2patch::put(crom, 0x600000 + p.ram, p.now);
    return n;
}

} // namespace m3
