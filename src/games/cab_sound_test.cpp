// The sound test's lists, its page's rows and its player (cab_sound_test.h).
#include "cab_module.h"
#include "core/board/model3.h"
#include "core/sound/sound_board.h"
#include <algorithm>
#include <cstdio>
#include <memory>

namespace cab {

// Found by playing every command A0 bank n on the board alone (cab603_headless M3_SOUND_SCAN; TECHNICAL 6)
const std::vector<SoundGroup>& sound_groups(int game) {
    static const std::vector<SoundGroup> d2 = {
        {0x11, {0x9D7FD5F5B3FFFFFDull, 0x00015FEAAB75FFDFull}},
        {0x12, {0x0000003FFF017FFFull, 0x0000000000000000ull}},
        {0x13, {0x0001FFFFFFFFFFFFull, 0x0000000000000000ull}},
        {0x14, {0xFFFFFFFFFFFFFFFFull, 0x7FFFFFFFFFFFFFFFull}},
        {0x15, {0x00000003FFFFFFFFull, 0x0000000000000000ull}},
        {0x16, {0x000000006DFFFFBFull, 0x0000000000000000ull}},
        {0x17, {0xFFFFFFFFFFFFFFBBull, 0x000000000000FFFFull}},
        {0x18, {0xFFFFFFFFFFFFFFFFull, 0x000000007FFFFFFFull}},
        {0x19, {0x000000000003FFFFull, 0x0000000000000000ull}},
        {0x1A, {0x0007FFFFFFFFFFFFull, 0x0000000000000000ull}},
        {0x1B, {0x00000000000003FFull, 0x0000000000000000ull}},
    };
    static const std::vector<SoundGroup> scud = {
        {0x10, {0x000000000000000Aull, 0x0000000000000000ull}},
        {0x11, {0xFFFFFFFF3E6BFBFAull, 0x75FFFFFFFFFEFFFFull}},
        {0x12, {0x000003EFFFFDFFFFull, 0x0000000000000000ull}},
    };
    return game == SOUND_SCUD ? scud : d2;
}

int sound_count(const SoundGroup& g) {
    int n = 0;
    for (uint64_t b : g.bits) for (; b; b &= b - 1) n++;
    return n;
}

int sound_number(const SoundGroup& g, int i) {
    for (int n = 0; n < 128; n++)
        if (g.bits[n >> 6] >> (n & 63) & 1 && i-- == 0) return n;
    return -1;
}

// ---- the page

namespace {
using ui::GameRow;
using ui::Request;
enum { ROW_GAME = Rows::SOUND_TEST + 1, ROW_MUSIC, ROW_GROUP, ROW_EFFECT, ROW_STOP };
}

void Rows::sound_page(std::vector<GameRow>& v) {
    sound.seen();
    if (!sound.have[sound_game]) sound_game = sound.have[SOUND_D2] ? SOUND_D2 : SOUND_SCUD;
    const SoundGroup& g = sound_groups(sound_game)[size_t(sound_group[sound_game])];
    char cmd[120];
    snprintf(cmd, sizeof cmd, "Left / right: the number. Press: play it. The sound board's command %02X %02X.", g.bank, sound_number(g, sound_effect[sound_game]));
    if (sound.have[SOUND_D2] && sound.have[SOUND_SCUD]) v.push_back({"Game", "Whose sounds.", GameRow::CHOICE, ROW_GAME});
    v.push_back({"Music", "Left / right: the number. Press: play it.", GameRow::CHOICE, ROW_MUSIC, -1, false, true});
    v.push_back({"Effects", "The effects and voices, in the groups the sound board keeps them in.", GameRow::CHOICE, ROW_GROUP});
    v.push_back({"Effect", cmd, GameRow::CHOICE, ROW_EFFECT, -1, false, true});
    v.push_back({"Stop", "Silence.", GameRow::BUTTON, ROW_STOP});
    v.push_back({"", "", GameRow::SECTION, 0});
    v.push_back({"Back", "", GameRow::BUTTON, -1});
}

std::string Rows::sound_value(int id) const {
    const SoundGroup& g = sound_groups(sound_game)[size_t(sound_group[sound_game])];
    auto of = [](int i, int n) { return std::to_string(i + 1) + " / " + std::to_string(n); };
    switch (id) {
    case ROW_GAME: return sound_game == SOUND_SCUD ? "Scud Race Plus" : "Daytona USA 2";
    case ROW_MUSIC: return of(sound_tune[sound_game], sound_tunes(sound_game));
    case ROW_GROUP: return "Group " + of(sound_group[sound_game], int(sound_groups(sound_game).size()));
    case ROW_EFFECT: return of(sound_effect[sound_game], sound_count(g));
    default: return "";
    }
}

Request Rows::sound_activate(const std::string& set, int id, int dir, ui::PageMove& move) {
    auto step = [&](int& v, int n) { v = ((v + dir) % n + n) % n; };
    const int k = sound_game;
    const auto& groups = sound_groups(k);
    switch (id) {
    case SOUND_TEST:
        sound_game = set == "scudplus" ? SOUND_SCUD : SOUND_D2;
        move.open = PAGE_SOUND;
        break;
    case ROW_GAME: sound_game = k == SOUND_D2 ? SOUND_SCUD : SOUND_D2; break;
    case ROW_MUSIC:
        if (dir) step(sound_tune[k], sound_tunes(k));
        else sound.ask(sound.tune, uint32_t(k << 16 | (sound_tune[k] + 1)));
        break;
    case ROW_GROUP: step(sound_group[k], int(groups.size())); sound_effect[k] = 0; break;
    case ROW_EFFECT: {
        const SoundGroup& g = groups[size_t(sound_group[k])];
        if (dir) step(sound_effect[k], sound_count(g));
        else sound.ask(sound.effect, uint32_t(k << 16 | g.bank << 8 | sound_number(g, sound_effect[k])));
        break;
    }
    case ROW_STOP: sound.ask(sound.stop, 0); break;
    default: break;
    }
    return Request::None;
}

// ---- the player (the game thread's: the 68000 core is shared, TECHNICAL 6)

struct SoundPlayer {
    std::unique_ptr<m3::SoundBoard> board;
    int game = -1;            // whose sounds it has
    bool failed[SOUND_GAMES] = {};
    int sounding = 0;         // samples until it counts as silent (0: a new effect needs no fresh board)
    uint64_t tune = 0, effect = 0, stop = 0;   // the asks answered
    int tune_on = -1;         // whose music board plays, -1 none
    bool on = false;
    std::vector<int16_t> buf;
};

// the board started again with its game's set-up, run past it at once (~1.3 s of its time)
static void fresh(SoundPlayer& p) {
    static const std::vector<uint8_t> setup[SOUND_GAMES] = {{0xA0, 0x00, 0x03, 0xA0, 0x75, 0x7F, 0xA7, 0x75, 0x7F}, {0xA0, 0x00, 0x02}};
    p.board->start_alone(setup[p.game]);
    p.buf.clear();
    p.board->run(m3::SoundBoard::SAMPLE_RATE * 13 / 10, p.buf);
    p.sounding = 0;
}

bool Module::sound_test(bool may) {
    SoundTest& t = game_rows.sound;
    const bool on = may && sh->has_audio && t.open();
    if (!player) {
        if (!on) return false;
        player = std::make_shared<SoundPlayer>();
    }
    SoundPlayer& p = *player;
    if (on != p.on) {   // opened: silence; left: the menus' own music again (music)
        p.on = on;
        sh->clear_audio();
        p.tune = t.tune; p.effect = t.effect; p.stop = t.stop;
        p.tune_on = -1;
        t.tune_on = false;
        if (!on) { p.board.reset(); p.game = -1; }
    }
    if (!on) return false;
    if (t.stop != p.stop) {
        p.stop = t.stop;
        sh->clear_audio();
        p.tune_on = -1;
        if (p.board && p.sounding) fresh(p);
    }
    if (t.tune != p.tune) {
        p.tune = t.tune;
        const int game = int(p.tune >> 16 & 0xFF), n = int(p.tune & 0xFF);
        sh->clear_audio();
        if (game == SOUND_SCUD) menu_dsbz.play_track(n); else menu_dsb.play_track(n);
        p.tune_on = game;
        printf("sound test: %s's music %d\n", game == SOUND_SCUD ? "Scud" : "Daytona 2", n);
    }
    if (t.effect != p.effect) {
        p.effect = t.effect;
        const int game = int(p.effect >> 16 & 0xFF);
        if (p.game != game && !p.failed[game]) {
            p.board = std::make_unique<m3::SoundBoard>();
            std::string err;
            if (p.board->load(sh->data_root + (game == SOUND_SCUD ? "/scudplus" : "/dayto2pe"), err)) { p.game = game; fresh(p); }
            else { fprintf(stderr, "sound test: %s\n", err.c_str()); p.failed[game] = true; p.board.reset(); p.game = -1; }
        }
        if (p.board && p.game == game) {
            if (p.sounding) fresh(p);   // the last one cut short (some never end)
            if (p.tune_on < 0) sh->clear_audio();   // heard at once
            for (uint8_t b : {uint8_t(0xA0), uint8_t(p.effect >> 8), uint8_t(p.effect)}) p.board->from_main(b);
            p.sounding = m3::SoundBoard::SAMPLE_RATE;
            printf("sound test: %s's effect %02x %02x\n", game == SOUND_SCUD ? "Scud" : "Daytona 2", int(p.effect >> 8 & 0xFF), int(p.effect & 0xFF));
        }
    }
    if (p.tune_on == SOUND_SCUD ? menu_dsbz.track_over() : p.tune_on == SOUND_D2 && menu_dsb.track_over()) p.tune_on = -1;   // played to its end: once
    t.tune_on = p.tune_on >= 0;
    if (p.tune_on < 0 && !p.sounding) return true;   // nothing to hear: nothing run
    const int rate = m3::SoundBoard::SAMPLE_RATE;
    while (sh->audio_queued() < rate * 4 * 12 / 100) {
        const int n = rate * 2 / 100;
        p.buf.clear();
        if (p.board && p.sounding) {
            p.board->run(n, p.buf);
            int peak = 0;
            for (int16_t v : p.buf) peak = std::max(peak, std::abs(int(v)));
            p.sounding = peak > 40 ? rate : std::max(0, p.sounding - n);
            const float k = sh->board.sfx_volume;
            for (int16_t& v : p.buf) v = int16_t(std::clamp(float(v) * k, -32768.0f, 32767.0f));
        }
        p.buf.resize(size_t(n) * 2, 0);
        if (p.tune_on == SOUND_SCUD) menu_dsbz.run(n, p.buf, 0);
        else if (p.tune_on == SOUND_D2) menu_dsb.run(n, p.buf, 0);
        sh->put_audio(p.buf);
        if (p.tune_on < 0 && !p.sounding) break;
    }
    return true;
}

} // namespace cab
