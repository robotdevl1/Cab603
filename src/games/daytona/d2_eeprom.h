// Daytona USA 2's operator settings in the board's EEPROM (93C46, 64 words),
// found by changing them one at a time in the game's TEST menu and comparing
// the EEPROM it saved (TECHNICAL.md 10b). Our code (MIT).
//
// As bytes (each word high byte first): 0-5 "M3SEGA"; 6-7 a CRC-16 (poly
// 0x1021, start 0, high byte first) of bytes 12-69; 12-69 the settings
// record; 70-127 the same record again. The game writes it when its TEST
// menu is left.
#pragma once
#include <vector>
#include "../../core/board/devices.h"
#include <algorithm>
#include <cstdint>

namespace m3 {

struct D2Settings {
    int difficulty = 1;      // 0 easy, 1 normal, 2 hard, 3 hardest
    bool advertise = true;   // sound in the attract
    int game_mode = 0;       // 0 normal (sprint), 1 grand prix, 2..6 100..500 miles
    int vocal = 1;           // 1 Mitsuyoshi, 0 Dennis (in every country: d2_patches.h)
    int country = 1;         // 0 international, 1 Japan, 2 USA, 3 export, 4 Australia
    int laps[3] = {8, 4, 2}; // beginner 8..16, advanced 4..12, expert 2..8 (normal mode)
    int coin_setting = 1;    // COIN/CREDIT SETTING #1..#27; #27 = free play
    bool free_play() const { return coin_setting == FREE_PLAY; }
    static constexpr int FREE_PLAY = 27;
};

namespace d2ee {
// offsets in the record (from byte 12)
enum { REC = 12, REC_LEN = 58, COIN_CHANGED = 4, COIN = 11, COUNTRY = 12, LINK_ID = 18, CAR_NUMBER = 19, CABINET = 20, DIFFICULTY = 21, ADVERTISE = 22,
       GAME_MODE = 23, MOTOR = 26, VOCAL = 27, LAPS = 31 };
inline uint8_t get(const Eeprom93C46& e, int i) { return uint8_t(i & 1 ? e.mem[i >> 1] & 0xff : e.mem[i >> 1] >> 8); }
inline void put(Eeprom93C46& e, int i, uint8_t v) {
    uint16_t& w = e.mem[i >> 1];
    w = uint16_t(i & 1 ? (w & 0xff00) | v : (w & 0x00ff) | (v << 8));
}
inline uint16_t crc(const Eeprom93C46& e) {
    uint16_t c = 0;
    for (int i = REC; i < REC + REC_LEN; i++) {
        c ^= uint16_t(get(e, i) << 8);
        for (int b = 0; b < 8; b++) c = uint16_t(c & 0x8000 ? (c << 1) ^ 0x1021 : c << 1);
    }
    return c;
}
inline bool valid(const Eeprom93C46& e) {
    static const char mark[] = "M3SEGA";
    for (int i = 0; i < 6; i++) if (get(e, i) != uint8_t(mark[i])) return false;
    return (get(e, 6) << 8 | get(e, 7)) == crc(e);
}
inline void fix_crc(Eeprom93C46& e) {
    uint16_t c = crc(e);
    put(e, 6, uint8_t(c >> 8));
    put(e, 7, uint8_t(c));
}
// a record byte in both copies, the CRC made again
inline void set(Eeprom93C46& e, int off, uint8_t v) {
    for (int copy = 0; copy < 2; copy++) put(e, REC + copy * REC_LEN + off, v);
    fix_crc(e);
}
// LINK ID: 0 SINGLE, 1 MASTER, 2 SLAVE, 3 LIVE
inline void set_link_id(Eeprom93C46& e, int id) { set(e, LINK_ID, uint8_t(id)); }
// CAR NUMBER (TEST menu, 1..8; linked cabinets must differ): stored minus 1
inline void set_car_number(Eeprom93C46& e, int n) { set(e, CAR_NUMBER, uint8_t(n - 1)); }
// the settings record (one copy), for the PCs joining a link
inline std::vector<uint8_t> record(const Eeprom93C46& e) {
    std::vector<uint8_t> r(REC_LEN);
    for (int i = 0; i < REC_LEN; i++) r[size_t(i)] = get(e, REC + i);
    return r;
}
inline void set_record(Eeprom93C46& e, const std::vector<uint8_t>& r) {
    static const char mark[] = "M3SEGA";
    for (int i = 0; i < 6; i++) put(e, i, uint8_t(mark[i]));
    for (int copy = 0; copy < 2; copy++)
        for (int i = 0; i < REC_LEN && i < int(r.size()); i++) put(e, REC + copy * REC_LEN + i, r[size_t(i)]);
    fix_crc(e);
}
} // namespace d2ee

// false when the EEPROM holds no settings yet (a new one: the game writes
// its defaults on its first boot)
inline bool d2_get_settings(const Eeprom93C46& e, D2Settings& s) {
    using namespace d2ee;
    if (!valid(e)) return false;
    auto at = [&](int o) { return int(get(e, REC + o)); };
    s.difficulty = std::clamp(at(DIFFICULTY), 0, 3);
    s.advertise = at(ADVERTISE) != 0;
    s.game_mode = std::clamp(at(GAME_MODE), 0, 6);
    s.vocal = at(VOCAL) ? 1 : 0;
    s.country = std::clamp(at(COUNTRY), 0, 4);
    s.laps[0] = std::clamp(at(LAPS), 8, 16);
    s.laps[1] = std::clamp(at(LAPS + 1), 4, 12);
    s.laps[2] = std::clamp(at(LAPS + 2), 2, 8);
    s.coin_setting = std::clamp(at(COIN), 1, 27);
    return true;
}

// writes both copies and the CRC; false (nothing written) when the EEPROM
// holds no settings yet
inline bool d2_set_settings(Eeprom93C46& e, const D2Settings& s) {
    using namespace d2ee;
    if (!valid(e)) return false;
    for (int copy = 0; copy < 2; copy++) {
        int r = REC + copy * REC_LEN;
        put(e, r + DIFFICULTY, uint8_t(std::clamp(s.difficulty, 0, 3)));
        put(e, r + ADVERTISE, s.advertise ? 1 : 0);
        put(e, r + GAME_MODE, uint8_t(std::clamp(s.game_mode, 0, 6)));
        put(e, r + VOCAL, s.vocal ? 1 : 0);
        put(e, r + COUNTRY, uint8_t(std::clamp(s.country, 0, 4)));
        put(e, r + LAPS, uint8_t(std::clamp(s.laps[0], 8, 16)));
        put(e, r + LAPS + 1, uint8_t(std::clamp(s.laps[1], 4, 12)));
        put(e, r + LAPS + 2, uint8_t(std::clamp(s.laps[2], 2, 8)));
        uint8_t coin = uint8_t(std::clamp(s.coin_setting, 1, 27));
        if (get(e, r + COIN) != coin) { put(e, r + COIN, coin); put(e, r + COIN_CHANGED, 1); }   // as the game's screen does
    }
    uint16_t c = crc(e);
    put(e, 6, uint8_t(c >> 8));
    put(e, 7, uint8_t(c));
    e.dirty = true;
    return true;
}

// Scud Race Plus (TECHNICAL.md 14): the same EEPROM framing (mark, CRC,
// record twice) and mostly Daytona 2's places (COIN +11, COUNTRY +12,
// CABINET +20, DIFFICULTY +21, ADVERTISE +22, GAME MODE +23, MOTOR +26),
// but COUNTRY 0 JAPAN, 1 USA, 2 EXPORT; +27 MULTI DISPLAY; no coin-changed
// mark; the laps at +28..+32 in the game's course order (its course index,
// work RAM 0x10FAA4): BEGINNER DAY, MEDIUM, BEGINNER NIGHT, EXPERT, SUPER
// BEGINNER, each from its default to 9 (used outside Japan, normal mode).
struct ScudSettings {
    enum { BD, MEDIUM, BN, EXPERT, SB, COURSES };
    static constexpr int LAPS_MIN[COURSES] = {4, 3, 4, 3, 6};
    static constexpr int LAPS_MAX = 9;
    int difficulty = 1;      // 0 easy, 1 normal, 2 hard, 3 hardest
    bool advertise = true;
    int game_mode = 0;       // 0 normal (sprint), 1 grand prix, 2 endurance
    int laps[COURSES] = {4, 3, 4, 3, 6};
    int country = 0;         // 0 Japan, 1 USA, 2 export
    int coin_setting = 1;    // 1..26, 27 free play
    bool free_play() const { return coin_setting == FREE_PLAY; }
    static constexpr int FREE_PLAY = 27;
};
namespace scudee { enum { LAPS = 28 }; }

inline bool scud_get_settings(const Eeprom93C46& e, ScudSettings& s) {
    using namespace d2ee;
    if (!valid(e)) return false;
    auto at = [&](int o) { return int(get(e, REC + o)); };
    s.difficulty = std::clamp(at(DIFFICULTY), 0, 3);
    s.advertise = at(ADVERTISE) != 0;
    s.game_mode = std::clamp(at(GAME_MODE), 0, 2);
    for (int c = 0; c < ScudSettings::COURSES; c++)
        s.laps[c] = std::clamp(at(scudee::LAPS + c), ScudSettings::LAPS_MIN[c], ScudSettings::LAPS_MAX);
    s.country = std::clamp(at(COUNTRY), 0, 2);
    s.coin_setting = std::clamp(at(COIN), 1, 27);
    return true;
}
inline bool scud_set_settings(Eeprom93C46& e, const ScudSettings& s) {
    using namespace d2ee;
    if (!valid(e)) return false;
    for (int copy = 0; copy < 2; copy++) {
        int r = REC + copy * REC_LEN;
        put(e, r + DIFFICULTY, uint8_t(std::clamp(s.difficulty, 0, 3)));
        put(e, r + ADVERTISE, s.advertise ? 1 : 0);
        put(e, r + GAME_MODE, uint8_t(std::clamp(s.game_mode, 0, 2)));
        for (int c = 0; c < ScudSettings::COURSES; c++)
            put(e, r + scudee::LAPS + c, uint8_t(std::clamp(s.laps[c], ScudSettings::LAPS_MIN[c], ScudSettings::LAPS_MAX)));
        put(e, r + COUNTRY, uint8_t(std::clamp(s.country, 0, 2)));
        put(e, r + COIN, uint8_t(std::clamp(s.coin_setting, 1, 27)));
    }
    fix_crc(e);
    e.dirty = true;
    return true;
}

} // namespace m3
