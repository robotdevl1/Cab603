// Cab603's board hooks (core split phase 1 step 2; TECHNICAL 18 "The core
// split, step 2: board hooks"): what Daytona 2 and the Scud graft add to the
// core's Model3. Set on every board Cab603 makes (attach, before load).
#pragma once
#include "core/board/board_hooks.h"
#include "core/sound/dsbz80.h"
#include "core/sound/sound_board.h"
#include <memory>
#include <string>
#include <vector>

namespace m3 {

struct D2Board : BoardHooks {
    // a Scud course in Daytona 2 (TECHNICAL 15): Scud's own music board,
    // loaded by the caller from Scud's ROMs; while race_tune is set (the
    // graft on), the DSB2 stream dsb.swap_start plays as Scud's tune race_tune here
    DsbZ80 race_music;
    int race_tune = 0, race_tune_on = 0;
    // the announcer's course call at Daytona's select (TECHNICAL 15 "The
    // announcer calls the Scud course"): PE sends A0 14 3B for BEGINNER (3C
    // MEDIUM, 3D EXPERT) when its select decides; while not 0 (set by the
    // Scud graft's hook, which passes the select on BEGINNER) a 3B after
    // A0 14 goes to the sound boards as this byte
    uint8_t course_call = 0;
    // SB's special cars (plan step 5d; TECHNICAL 15 "Scud's sound board
    // alone"): Scud's own sound board, run alone beside ours for the horn,
    // meow, shell and boost. special_sounds(), each frame after the graft's
    // hook: on = an SB race with a special; dir = Scud's data (loaded once);
    // cmds = the hook's commands (0xA0XXXX), taken. Mixed as effects; not run
    // after SPECIAL_QUIET samples without a command
    std::unique_ptr<SoundBoard> special_sound;
    bool special_sound_failed = false;
    uint64_t special_quiet = 0;
    float special_volume = 1.0f;     // against Daytona's effects (a default; by ear)
    std::vector<int16_t> special_mix;
    void special_sounds(Model3& b, const std::string& dir, bool on, std::vector<uint32_t>& cmds);
    bool special_on() const;         // Scud's sound board running alone (for the reports)

    void patch_program(const Config& cfg, std::vector<uint8_t>& crom) override;
    std::vector<std::pair<uint32_t, uint32_t>> engine_samples(const Config& cfg) override;
    std::vector<std::pair<uint32_t, uint32_t>> voice_samples(const Config& cfg, float& gain) override;
    bool settings_written(const Eeprom93C46& e) override;
    void make_single(Eeprom93C46& e) override;
    uint8_t sound_byte(Model3& b, uint8_t v, const uint8_t last[2]) override;
    void add_music(Model3& b, int line, int n, std::vector<int16_t>& out, size_t first) override;
    void add_effects(Model3& b, int n, std::vector<int16_t>& out, size_t first) override;
};

// Cab603's hooks set on a board (before Model3::load)
void d2_attach(Model3& b);
// the board's D2Board (set by d2_attach)
D2Board& d2_board(Model3& b);

} // namespace m3
