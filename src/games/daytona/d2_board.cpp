// Cab603's board hooks: d2_board.h
#include "d2_board.h"
#include "d2_eeprom.h"
#include "d2_patches.h"
#include "core/board/model3.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace m3 {

namespace { constexpr uint64_t SPECIAL_QUIET = SoundBoard::SAMPLE_RATE * 4; }   // the longest sound ~1.5 s

void D2Board::special_sounds(Model3& b, const std::string& dir, bool on, std::vector<uint32_t>& cmds) {
    if (!on || !b.sound_enabled) {
        if (special_sound) special_sound->stop_alone();   // not run (started again at the next such race)
        cmds.clear();
        return;
    }
    if (!special_sound && !special_sound_failed) {
        special_sound = std::make_unique<SoundBoard>();
        std::string err;
        if (!special_sound->load(dir, err)) { fprintf(stderr, "Scud's sound board: %s\n", err.c_str()); special_sound.reset(); special_sound_failed = true; }
    }
    if (!special_sound) { cmds.clear(); return; }
    if (!special_sound->alone()) { special_sound->start_alone({0xa0, 0x00, 0x02}); special_quiet = 0; }   // Scud's own set-up (its main board's)
    for (uint32_t c : cmds) {
        for (int i = 2; i >= 0; i--) {
            const uint8_t byte = uint8_t(c >> (8 * i));
            special_sound->send(byte);   // (after its set-up)
        }
        special_quiet = 0;
    }
    cmds.clear();
}

bool D2Board::special_on() const { return special_sound && special_sound->alone(); }

void D2Board::patch_program(const Config& cfg, std::vector<uint8_t>& crom) {
    d2_patch_vocal_any_country(cfg.set, crom);   // VOCAL in every country (d2_patches.h)
    if (!getenv("M3_NO_FAR_CARS")) {   // cars far off drawn, with their full model (d2_patches.h); debug: the program's own steps, or another reach
        const char* reach = getenv("M3_FAR_CARS");
        d2_patch_far_cars(cfg.set, crom, reach ? float(atof(reach)) : FAR_CARS_REACH);
    }
}

bool D2Board::settings_written(const Eeprom93C46& e) { return d2ee::valid(e); }

// the player's engines in the sample ROMs: the blocks of looped samples the
// throttle moves (TECHNICAL 14 "The engine's own volume")
std::vector<std::pair<uint32_t, uint32_t>> D2Board::engine_samples(const Config& cfg) {
    if (cfg.set == "dayto2pe") return {{0x3f3676, 0x44199e}, {0xda29c8, 0xe292d6}};
    if (cfg.set == "daytona2") return {{0x42395c, 0x475a8e}};
    if (cfg.set == "scudplus") return {{0x008ca6, 0x01d616}, {0x4c4b27, 0x4d5918}, {0x51a018, 0x53777c}};
    return {};
}

// the pit crew's voices, quiet in the game's own mix: banks 14 (02-0B, 0D-0F,
// 11-1B; between them the announcer's) and 15 of the sound commands, whole
// samples of the sound program's table (TECHNICAL 14 "The pit crew's voices")
std::vector<std::pair<uint32_t, uint32_t>> D2Board::voice_samples(const Config& cfg, float& gain) {
    gain = 2.0f;
    if (cfg.set == "dayto2pe") return {{0x064726, 0x096fce}, {0x0a59e2, 0x0b3a44}, {0x0ba8f4, 0x0e98ca}, {0x36c2e0, 0x3f2db4}};
    if (cfg.set == "daytona2") return {{0x06472a, 0x0a5a90}, {0x0b44a4, 0x0c8a72}, {0x0cf922, 0x112e0e}, {0x396e68, 0x41d93c}};
    gain = 1.0f;
    return {};
}

void D2Board::make_single(Eeprom93C46& e) { d2ee::set_link_id(e, 0); }

uint8_t D2Board::sound_byte(Model3&, uint8_t v, const uint8_t last[2]) {
    if (course_call && v == 0x3B && last[0] == 0xA0 && last[1] == 0x14) return course_call;   // the announcer calls the grafted Scud course
    return v;
}

void D2Board::add_music(Model3& b, int line, int n, std::vector<int16_t>& out, size_t first) {
    if (!race_music.present()) return;
    const int want = race_tune && b.dsb.race_swapped() ? race_tune : 0;
    if (want != race_tune_on) { race_music.next_track(want); race_tune_on = want; printf("music: Scud race tune %d (frame %llu, line %d)\n", want, (unsigned long long)b.frame, line); }
    race_music.volume = b.dsb.volume * b.dsb.swap_level() * 2.0f;   // Scud's tunes ~half Daytona's level (1260-1790 rms against 2970)
    race_music.run(n, out, first);
}

void D2Board::add_effects(Model3& b, int n, std::vector<int16_t>& out, size_t first) {
    if (!(special_sound && special_sound->alone() && (!special_sound->ready() || special_quiet < SPECIAL_QUIET))) return;
    special_mix.clear();
    special_sound->run(n, special_mix);
    special_quiet += uint64_t(n);
    const float k = b.sfx_volume * special_volume;
    for (size_t i = 0; i < special_mix.size() && first * 2 + i < out.size(); i++)
        out[first * 2 + i] = int16_t(std::clamp(int(out[first * 2 + i]) + int(float(special_mix[i]) * k), -32768, 32767));
}

void d2_attach(Model3& b) { b.hooks = std::make_shared<D2Board>(); }

D2Board& d2_board(Model3& b) { return static_cast<D2Board&>(*b.hooks); }

} // namespace m3
