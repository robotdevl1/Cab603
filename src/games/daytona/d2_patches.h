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

// Cars far off keep a good model (TECHNICAL 10b "The far cars' models"). The program gives each AI
// car one of four models by distance (car +0x108: 4 to 40 units, 3 to 80, 2 to 160, 1, a flat box
// of 16 polygons, to 240, none beyond), then takes levels off the farthest until all cars cost at
// most 3000 polygons: sized for the arcade board, and seen as cars changing colour far away. Now 4
// all the way, and a total that is never met. The 240 stays: the program takes a car not drawn
// (level 0) as out of sight (0x55AB0). Returns how many of the nine numbers are ours.
inline int d2_patch_far_cars(const std::string& set, std::vector<uint8_t>& crom) {
    const uint32_t steps = set == "dayto2pe" ? 0xC50D8 : set == "daytona2" ? 0xB378C : 0;     // four floats, nearest first
    const uint32_t most = set == "dayto2pe" ? 0xC5100 : 0xB37A0;                              // five words, by course
    if (!steps || 0x600000 + most + 20 > crom.size()) return 0;
    auto f = [](float v) { uint32_t u; memcpy(&u, &v, 4); return u; };
    const uint32_t at[9] = {steps, steps + 4, steps + 8, steps + 12, most, most + 4, most + 8, most + 12, most + 16};
    const uint32_t was[9] = {f(40), f(80), f(160), f(240), 3000, 3000, 3000, 3000, 3000};
    const uint32_t now[9] = {f(240), f(240), f(240), f(240), 30000, 30000, 30000, 30000, 30000};
    int is_was = 0, is_now = 0;
    for (int i = 0; i < 9; i++) {
        const uint32_t w = d2patch::word(crom, 0x600000 + at[i]);
        is_was += w == was[i]; is_now += w == now[i];
    }
    if (is_now == 9) return 9;
    if (is_was != 9) { fprintf(stderr, "patch at %06x: not the expected numbers, left alone\n", steps); return 0; }
    for (int i = 0; i < 9; i++) d2patch::put(crom, 0x600000 + at[i], now[i]);
    return 9;
}

} // namespace m3
