// The sound test (Settings > Sound test; TECHNICAL 6 "The sound test"): every
// tune of the music boards and every effect of the sound boards, as the
// 16-bit games had. The page's rows are cab::Rows' (sound_page); SoundTest
// carries what they ask to the game thread, which plays it on boards of its
// own (cab::Module::sound_test). Our code (MIT).
#pragma once
#include <atomic>
#include <chrono>
#include <cstdint>
#include <vector>

namespace cab {

enum SoundGame { SOUND_D2, SOUND_SCUD, SOUND_GAMES };

// a game's effects: the commands (A0 bank n) that sound, by bank (a group)
struct SoundGroup { uint8_t bank; uint64_t bits[2]; };   // bits: n 0-63, 64-127
const std::vector<SoundGroup>& sound_groups(int game);
int sound_count(const SoundGroup& g);
int sound_number(const SoundGroup& g, int i);   // the i-th that sounds: its n (-1: none)
inline int sound_tunes(int game) { return game == SOUND_SCUD ? 9 : 18; }

struct SoundTest {
    std::atomic<bool> have[SOUND_GAMES] = {};   // its ROMs are made
    // asked by the page: a tune, an effect; each ask counted in the high bits, so the same one plays again
    std::atomic<uint64_t> tune{0}, effect{0}, stop{0};
    void ask(std::atomic<uint64_t>& what, uint32_t v) { what = ((what.load() >> 32) + 1) << 32 | v; }
    std::atomic<bool> tune_on{false};           // (from the game thread) a tune plays
    // the page is open: said every frame it is drawn, so that any way out of it ends the sound
    void seen() { last_seen = now(); }
    bool open() const { return now() - last_seen.load() < 400; }

private:
    static int64_t now() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
    std::atomic<int64_t> last_seen{-1000000};
};

} // namespace cab
