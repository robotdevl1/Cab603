// Cab603's app::GameModule hooks on the game thread (the menus' music, our
// course select's hold, Scud's graft, SUPER BEGINNER's bowling, the dome's
// choice, the scene's additions, the sound's swaps, the sheets' course map,
// what each frame carries) and on the picture's (the course photo, the
// badge, the bowling overlay, the packs' sheets). Moved out of main.cpp
// (core split step 6b; TECHNICAL 18). Our code (MIT).
#include "cab_module.h"
#include "core/board/model3.h"
#include "core/video/scene.h"
#include "core/video/tilegen.h"
#include "daytona/hud_spread.h"
#include "daytona/d2_board.h"
#include "daytona/drive.h"
#include "daytona/racer.h"
#include <algorithm>
#include <cstring>
#include <utility>

namespace cab {

static bool is_daytona(const std::string& set) { return set == "dayto2pe" || set == "daytona2"; }

// Scud's selects tune carried on from our course select over Daytona's
// car / transmission selects (their own stream swapped out, TECHNICAL
// 15 "SUPER BEGINNER's music"): mixed into the board's sound (audio)
bool Module::carrying(int m) {
    return (m == app::GAME || m == app::PAUSED || m == app::SCREEN) && sh->has_audio && have_menu_dsbz && tune_playing == (0x100 | 6) && sh->board.dsb.select_swapped();
}

// keeps 0.15-0.3 s of the menu's music queued: the game's own board's tunes
void Module::music(int m) {
    m3::Model3& board = sh->board;
    const bool scud = board.dsbz.present();
    if (sound_test(m == app::MENU || (m == app::PAUSED && link_phase == 0))) { tune_playing = 0; return; }   // (a linked race goes on under the pause)
    if (m != app::SCREEN && carrying(m)) return;
    int want = 0;
    if (m == app::MENU && sh->has_audio) {
        if (scud && have_menu_dsbz && menu_tune_scud.load()) want = 0x100 | menu_tune_scud.load();
        else if (!scud && have_menu_dsb) want = menu_tune.load();
    }
    if (m == app::SCREEN && sh->has_audio && have_menu_dsbz) want = 0x100 | 6;   // Scud's selects tune at our course select
    const int n_want = want & 0xff;
    if (want != tune_playing) {
        if (!(m == app::GAME && tune_playing == (0x100 | 6))) sh->clear_audio();   // a carried tune ends under the game's sound
        const bool same_board = (want & 0x100) == (tune_playing & 0x100) && tune_playing;
        if (want & 0x100) { if (same_board) menu_dsbz.next_track(n_want); else if (want) menu_dsbz.play_track(n_want); }
        else if (want) { if (same_board) menu_dsb.next_track(n_want); else menu_dsb.play_track(n_want); }   // running: straight on
        tune_playing = want;
    }
    if (!want || carrying(m)) return;   // (our course select: carried over Daytona's own, its voice heard: audio)
    if (want & 0x100 ? menu_dsbz.track_over() : menu_dsb.track_over()) {   // once more
        if (want & 0x100) menu_dsbz.play_track(n_want); else menu_dsb.play_track(n_want);
    }
    const int bytes_per_s = m3::Dsb2::OUT_RATE * 4;
    while (sh->audio_queued() < bytes_per_s * 15 / 100) {
        const int n = m3::Dsb2::OUT_RATE * 3 / 100;
        tune_buf.assign(size_t(n) * 2, 0);
        if (m == app::SCREEN) menu_dsbz.volume = board.dsb.volume * 2.0f;   // in Daytona: Scud's tunes ~half its level (as Model3::race_music)
        if (want & 0x100) menu_dsbz.run(n, tune_buf, 0); else menu_dsb.run(n, tune_buf, 0);
        menu_dsbz.volume = board.dsb.volume;
        sh->put_audio(tune_buf);
    }
}

bool Module::before_restart(m3::Model3& board) {
    m3::scud_graft::undo(board, scud_hook.applied);   // Daytona's own bytes back before anything is reloaded
    scud_hook = m3::scud_graft::Hook{};
    // our select's sound swap (set while it asks, with no graft in for undo to clear):
    // left on, a linked session's selects played Scud's tune over a silenced stream
    board.dsb.swap_start = board.dsb.swap_other = board.dsb.swap_select = 0;
    board.dsb.swap_recheck();
    m3::d2_board(board).course_call = 0;
    scud_ask = 0;
    scud_timer = -1;
    const int lp = link_phase;
    link_starting = lp == 1;
    if (lp >= 2) {
        // the end of a linked session: its EEPROM was the link's, the player's own comes back from the save
        board.comm.link = false;
        board.comm.port = nullptr;
        lobby.link.close_all();
        link_phase = 0;
        return false;
    }
    return true;
}

void Module::set_loaded(m3::Model3&) { dome_choice = m3::DomeChoice{}; }

// our course select over Daytona's: the board runs on under it (neutral
// inputs: Hook::inputs) until a course is picked, and holds just before
// Daytona's own timer would decide (the pick then made, or its scenery
// pack still being made)
bool Module::hold(m3::Model3& board) {
    if (!scud_hook.asking || scud_course_dev >= 0) return false;
    // Daytona's select music (the DSB2's stream 0A) silent under Scud's tune,
    // the rest of its sound heard: the announcer's "please select a race
    // course" (the SCSP's; TECHNICAL 15 "Daytona's voice at our select")
    if (sh->has_audio && have_menu_dsbz && board.dsb.swap_select != m3::scud_graft::SELECT_STREAM) {
        board.dsb.swap_select = m3::scud_graft::SELECT_STREAM;
        board.dsb.swap_recheck();
    }
    const uint32_t t = m3::scud_graft::Hook::select_timer(board);
    if (scud_ask == 2) { scud_hook.choose(scud_chosen, scud_mirror); scud_ask = 0; scud_timer = -1; select_clock.open(); return false; }
    int z = 0;
    if (scud_ask.compare_exchange_strong(z, 1)) { select_clock.open(); select_anim = 0; }   // (nothing of PE's cards up yet)
    const bool running = select_clock.step(t);   // (before, in the intro, a leftover value)
    scud_timer = running ? int(t > SelectClock::HOLD_AT ? t - SelectClock::HOLD_AT : 0) : -1;
    return running && t <= SelectClock::HOLD_AT;
}

// the boot's black screens with text (the boot ROM's tests, the system
// screen, GAME ASSIGNMENTS, BotE's and Scud's WARNING: game mode 0 and 1 in
// all three games, TECHNICAL 2b "The boot run fast")
bool Module::booted(m3::Model3& board) { return board.ram[board.cfg.set == "scudplus" ? 0x104005 : 0x105005] >= 2; }

// M3_SCUD_COURSE: Daytona's select passed as quickly as it goes (ours: "course decided" shown at the arcade's pace)
bool Module::fast(m3::Model3&) { return scud_hook.unseen() && scud_course_dev >= 0; }

void Module::inputs(m3::Model3& board) {
    scud_hook.ask = board.cfg.set == "dayto2pe" && (scud_course_dev >= 0 || scud_courses) && link_phase == 0;
    scud_hook.inputs(board);
    if (drive_from && board.frame >= drive_from && !scud_hook.asking && !scud_hook.passing) m3::drive(board, false);   // (not over the hook's wheel at Daytona's select)
    if (race_from && board.frame >= race_from && !scud_hook.asking && !scud_hook.passing) m3::race(board);
}

void Module::after_frame(m3::Model3& board) {
    if (board.cfg.set == "scudplus") {
        // Scud's game mode (0x104005; program_map scud game_mode): 0x11 START
        // and its selects (course, car, AT / MT), 0x13-0x15 the race
        // (the countdown on): as Daytona's, the pad's Start there START
        // held, here the pause menu at once (the specials' START on X)
        const uint8_t m = board.ram[0x104005];
        board_selecting = m == 0x11;
        board_racing = m >= 0x13 && m <= 0x15;
    } else {
        board_selecting = board.cfg.set == "dayto2pe" && board.ram[0x105005] == 0x0d;
        board_racing = is_daytona(board.cfg.set) && board.ram[0x105005] >= 0x0e && board.ram[0x105005] <= 0x11;
    }
    // Change view in a race: VIEW1 to VIEW4 in turn, but VIEW2 has two cameras in both games, the second by pressing
    // it again (TECHNICAL 9 "The second camera on VIEW2"): Daytona's bonnet then driver's seat, Scud's wheel then cabin
    {
        const bool scud = board.cfg.set == "scudplus";
        const uint8_t button = board.ram[scud ? 0x1042c3 : 0x1052c3], camera = board.ram[scud ? 0x1042c0 : 0x1052e5];
        const bool toy = !scud && scud_hook.special_drawn(board) >= 0;   // a special car has no cabin: the second shows nothing more
        board_next_view = !board_racing || !(scud || board.cfg.set == "dayto2pe") || button > 3 ? -1
                        : button == 1 && !toy && camera == (scud ? 4 : 1) ? 1 : (button + 1) & 3;
    }
    if (is_daytona(board.cfg.set)) dome_choice.frame(board.ram.data(), board.inputs.in2);
    if (board.cfg.set == "dayto2pe") {
        const int was = scud_hook.racing();
        scud_hook.rolling = scud_rolling;
        {   // a Scud course's laps: the Scud laps settings (Scud's own by default)
            std::lock_guard<std::mutex> l(arcade_mu);
            for (int c = 0; c < 5; c++) scud_hook.laps[c] = scud_arcade.laps[c];
        }
        scud_hook.frame(board, [&](int n, m3::scud_graft::Graft& g) {
            std::string e;
            if (scud_crom.empty()) {
                if (FILE* f = fopen((sh->data_root + "/scudplus/crom.bin").c_str(), "rb")) {
                    fseek(f, 0, SEEK_END);
                    scud_crom.resize(size_t(ftell(f)));
                    fseek(f, 0, SEEK_SET);
                    if (fread(scud_crom.data(), 1, scud_crom.size(), f) != scud_crom.size()) scud_crom.clear();
                    fclose(f);
                }
            }
            auto& d2 = m3::d2_board(board);
            if (!d2.race_music.present() && d2.race_music.load(sh->data_root + "/scudplus")) {   // its race tunes
                d2.race_music.reset();
                d2.race_music.volume = board.dsb.volume;
            }
            if (m3::scud_graft::make(board.crom, scud_crom, n, g, e)) return true;
            fprintf(stderr, "Scud course %d: %s\n", n, e.c_str());
            return false;
        });
        if (scud_hook.asking && scud_course_dev >= 0) scud_hook.choose(scud_course_dev, mirror_dev);   // else our select (hold, the board stopped)
        if (scud_ask == 0) scud_passing = scud_hook.unseen();
        m3::d2_board(board).special_sounds(board, sh->data_root + "/scudplus", scud_hook.special_now(board) >= 0 || scud_hook.signs(), scud_hook.sounds);   // the signs hit, SB's special: Scud's sound board
        if (scud_hook.racing() >= 0 && scud_hook.racing() != was) scud_packs->want(scud_hook.racing());
        // SUPER BEGINNER's bowling pins (scud_bowling.h): a new game each time it is raced
        if (scud_hook.racing() == m3::bowling::COURSE) {
            if (was != m3::bowling::COURSE) bowling.reset();
            if (!bowling.art)   // Scud's pin map art, from the course's pack once it is loaded
                if (auto p = scud_packs->pack(m3::bowling::COURSE); p && !p->hud_art.empty())
                    bowling.art = std::make_shared<const std::vector<uint32_t>>(p->hud_art);
            if (!hit_art || scud_hook.toy_kinds.empty())   // the tank's hit row and the toys' kinds, the same (plan step 5g)
                if (auto p = scud_packs->pack(m3::bowling::COURSE)) {
                    if (!p->hit_art.empty()) hit_art = std::make_shared<const std::vector<uint32_t>>(p->hit_art);
                    scud_hook.toy_kinds = p->toy_kinds;
                }
            bowling.frame(board);
        }
        if (scud_hook.signs()) signs.frame(board, scud_hook.graft.signs, scud_hook.sounds);
        if (scud_hook.racing() != was)
            printf("course: %s\n", scud_hook.racing() >= 0 ? ("Scud Race's " + std::to_string(scud_hook.racing())).c_str() : "Daytona's BEGINNER");
    }
    if (board.comm.link_lost && link_phase == 2 && !link_lost_seen) link_lost_seen = true;
}

void Module::scene(m3::Model3& board, m3::Scene& sc) {
    m3::RaceExtras& rx = m3::race_extras(sc);   // Daytona's additions to the walk: the pack, toys, the car shadow (race_extras.h)
    rx.st = &race_state;
    rx.pack_hold = scud_hook.racing() >= 0 ? scud_packs->pack(scud_hook.racing()) : nullptr;
    rx.pack = rx.pack_hold ? rx.pack_hold.get()
            : dome_ready && scud_hook.racing() < 0 && dome_choice.dome(opts.beginner) ? &dome : nullptr;
    sc.recolour.clear();   // PE's select corners blue: the dome chosen, a special car asked
    if (dome_ready && dome_choice.blue) sc.recolour.push_back({m3::PE_SELECT_CORNERS, 0x0000ff});
    if (scud_hook.special_asked(board)) sc.recolour.push_back({m3::PE_CAR_CORNERS, 0x0000ff});
    sc.hide.clear();
    if (our_select())   // our select over Daytona's (and its "course decided" after the pick): its checker and turning car (0x30200-0x30310), its red bracket
        sc.hide = {{0x30200, 0x30310}, {0x7A200, 0x7A210}};
    rx.objects.clear();
    rx.objects_hide.clear();
    if (rx.pack_hold && scud_hook.racing() == m3::bowling::COURSE) { bowling.objects(rx.objects); rx.objects_hide = {m3::bowling::PIN_NODE}; }
    if (rx.pack_hold && scud_hook.signs()) { signs.objects(scud_hook.graft.signs, rx.objects); rx.objects_hide = scud_hook.graft.signs.nodes; }
    if (rx.pack) rx.pack->track_at(board.frame, rx.objects);   // SB's cat and rat, on their own clock
    rx.toy_cars.clear();
    rx.toy_lifts.clear();
    if (rx.pack_hold && scud_hook.racing() == m3::bowling::COURSE) { m3::bowling::car_places(board, rx.toy_cars, toy_last); m3::bowling::car_lifts(board, rx.toy_lifts, lift_last); }
    else { toy_last.clear(); lift_last.clear(); }   // SB's toys in place of the AI cars
    rx.attract = is_daytona(board.cfg.set) && board.ram[m3::PE_MODE] < 0x0c;
    rx.challenge = !rx.attract && is_daytona(board.cfg.set) && board.ram[m3::PE_RACE_COURSE] == 0;
    if (board.cfg.step >= 0x20) m3::bowling::car_places(board, rx.player_car, player_last, 1);   // the player's car's place (its shadow)
    else { rx.player_car.clear(); player_last.clear(); }
    if (race_state.headlights && board.cfg.step >= 0x20 && rx.pack) m3::bowling::car_ways(board, rx.lamp_cars);   // (its headlights)
    else rx.lamp_cars.clear();
    sc.mirror = scud_hook.mirrored(board);
    sc.map_node = m3::PE_MAP_NODE;   // PE's HUD map: flipped about its own middle in a mirrored race
    rx.player_toy = scud_hook.special_drawn(board);
    rx.player_toy_goal = board.ram[0x105005] >= 0x12;   // GOAL! on: the orbit round the toy pushed out
    scud_hook.lap_board(board, rx.board_done, rx.board_laps);   // Scud's LED lap board (bug 24)
    rx.board_frame = board.frame;
    rx.player_boost = rx.player_toy >= 0 && scud_hook.boosting();
    if (rx.pack && rx.player_toy >= 0 && scud_hook.sp.shell.live) {   // the tank's shell (plan step 5c)
        const auto& shl = scud_hook.sp.shell;
        rx.pack->shells_at({shl.p[0], shl.p[1], shl.p[2], shl.v[0], shl.v[1], shl.v[2]}, rx.objects);
    }
}

static bool packs_making(m3::SceneryPacks& packs) {
    bool making = false;
    for (int n = 0; n < m3::SceneryPacks::COURSES; n++) making |= packs.state(n) == m3::SceneryPacks::MAKING;
    return making;
}

std::string Module::slow_status(m3::Model3& board) {
    char line[300];
    snprintf(line, sizeof line, "mode %02x, course %d, special %d (its sound board %s), Scud pack being made %s",
             board.ram[0x105005], scud_hook.racing(), scud_hook.special_now(board),
             m3::d2_board(board).special_on() ? "on" : "off", packs_making(*scud_packs) ? "yes" : "no");
    return line;
}

void Module::numbers(m3::Model3& board, app::GameNumbers& n) {
    n.game_mode = is_daytona(board.cfg.set) ? int(board.ram[0x105005]) : -1;
    n.course = board.cfg.set == "dayto2pe" ? scud_hook.racing() : -1;
    n.special = board.cfg.set == "dayto2pe" ? scud_hook.special_now(board) : -1;
    if (board.frame % 60 == 0) making = packs_making(*scud_packs);
    n.making = making;
}

std::string Module::dump_state(m3::Model3& board) {
    app::GameNumbers n;
    n.game_mode = is_daytona(board.cfg.set) ? int(board.ram[0x105005]) : -1;
    char line[400];
    snprintf(line, sizeof line, "game mode %02x, course %d, mirrored %d, special %d (its sound board %s), Scud race music %s, link phase %d",
             n.game_mode & 0xff, board.cfg.set == "dayto2pe" ? scud_hook.racing() : -1,
             board.cfg.set == "dayto2pe" ? int(scud_hook.mirrored(board)) : 0, board.cfg.set == "dayto2pe" ? scud_hook.special_now(board) : -1,
             m3::d2_board(board).special_on() ? "on" : "off", m3::d2_board(board).race_music.present() ? "loaded" : "no", int(link_phase));
    return line;
}

void Module::dump(FILE* f, m3::Model3&, const m3::Scene* sc) {
    fprintf(f, "Scud packs (0..4):");
    for (int n = 0; n < m3::SceneryPacks::COURSES; n++) fprintf(f, " %d", int(scud_packs->state(n)));
    fprintf(f, " (states, MAKING = %d)\n", int(m3::SceneryPacks::MAKING));
    if (const auto* rx = sc ? m3::race_extras(*sc) : nullptr)
        fprintf(f, "the last 3D scene's additions (race_extras): %zu objects, %zu toy cars\n", rx->objects.size(), rx->toy_cars.size() / 6);
}

bool Module::audio(m3::Model3& board, int m) {
    const bool carry = carrying(m);
    if (carry != carried) {
        carried = !carried;
        printf("music: Scud's selects tune %s (frame %llu, %.1f s)\n", carried ? "carried over Daytona's selects" : "ends", (unsigned long long)board.frame, sh->clock());
    }
    if ((m == app::GAME || m == app::SCREEN) && carry) {   // the carried tune, at the level the game gives its own select stream (its fades)
        menu_dsbz.volume = board.dsb.volume * board.dsb.swap_level() * 2.0f;
        if (menu_dsbz.track_over()) menu_dsbz.play_track(6);
        menu_dsbz.run(int(board.audio.size() / 2), board.audio, 0);
        menu_dsbz.volume = board.dsb.volume;
    }
    // a mirrored Scud race: left and right swapped with the picture
    // (only while racing it: Hook::mirrored, so the result screens are not)
    if (board.cfg.set == "dayto2pe" && scud_hook.mirrored(board))
        for (size_t i = 0; i + 1 < board.audio.size(); i += 2) std::swap(board.audio[i], board.audio[i + 1]);
    return carry;
}

// a Scud course grafted: its map in Daytona's course-map texture (page 0,
// 128x128 at 1664,256, format 0: RGB555, bit 15 clear) on "course decided",
// where it flies to the car select's corner; in our copy only (the board
// untouched), and only then (other screens may use that place)
void Module::sheets(m3::Model3& board, app::SheetCopy& sc, bool tex) {
    static constexpr int MX = 1664, MY = 256, MS = 128;
    const int want = scud_hook.unseen() && scud_hook.racing() >= 0 ? scud_hook.racing() * 2 + (scud_hook.mirror ? 1 : 0) : -1;
    if (!tex && want == map_patched) return;
    std::lock_guard<std::mutex> l(sc.mu);
    if (!tex)   // Daytona's own back first
        for (int y = 0; y < MS; y++)
            memcpy(&sc.sheet0[size_t(MY + y) * 2048 + MX], &board.real3d.texture_ram[0][size_t(MY + y) * 2048 + MX], MS * 2);
    std::lock_guard<std::mutex> lm(course_map_mutex);
    if (want >= 0 && !course_map[want >> 1].empty()) {
        const uint32_t* mp = course_map[want >> 1].data();
        for (int y = 0; y < MS; y++)
            for (int x = 0; x < MS; x++) {
                const uint32_t c = mp[size_t(y) * MS + size_t(want & 1 ? MS - 1 - x : x)];
                sc.sheet0[size_t(MY + y) * 2048 + size_t(MX + x)] = uint16_t((c >> 3 & 31) << 10 | (c >> 11 & 31) << 5 | (c >> 19 & 31));
            }
    }
    sc.version++;
    map_patched = want;
}

std::unique_ptr<app::FrameExtra> Module::new_extra() { return std::make_unique<Extra>(); }

void Module::publish(m3::Model3& board, m3::TileMem& tiles, app::FrameExtra* fx) {
    Extra& w = static_cast<Extra&>(*fx);
    // our select over Daytona's: its cards (layer 2; their maps on
    // layer 3 while they drop in, the select's intro) and lap badges
    // (layer 0's row) left out (TECHNICAL 15 "PE's course select: nodes, ...")
    const bool ours = our_select();   // (unseen: after the pick, "course decided")
    tiles.layers_off = ours ? (1 << 2 | 1 << 3) : 0;
    if (ours) {
        const uint8_t* tr = board.tile_ram.data();
        auto rows_hold = [&](int layer, int r0, int r1) {   // any tile other than blank (0 / 0x0020) in those map rows
            for (int r = r0; r <= r1; r++)
                for (int c = 0; c < 64; c++) {
                    const uint8_t* t = tr + layer * 0x2000 + (r * 64 + c) * 2;
                    const unsigned v = unsigned(t[0]) << 8 | t[1];
                    if (v != 0 && v != 0x0020 && v != 0x2000) return true;
                }
            return false;
        };
        auto scroll = [&](int layer, int& dx, int& dy) {   // as tilegen's draw_layer reads it
            const uint64_t reg = board.layer_scroll[layer >> 1];
            const uint32_t d = __builtin_bswap32((layer & 1) ? uint32_t(reg) : uint32_t(reg >> 32));
            int sx = d & 0x1ff, sy = (d >> 16) & 0x1ff;
            if (sx >= 256) sx -= 512;
            if (sy >= 256) sy -= 512;
            dx = -sx; dy = -sy;   // a line shows map x + sx: the content moves by -sx
        };
        int x2, y2, x3, y3;
        scroll(2, x2, y2);
        scroll(3, x3, y3);
        select_anim = uint32_t(rows_hold(2, 9, 15)) | uint32_t(rows_hold(3, 16, 31)) << 1 | uint32_t(rows_hold(2, 40, 46)) << 2 |
                      uint32_t(uint8_t(int8_t(std::clamp(x2, -128, 127)))) << 8 | uint32_t(uint8_t(int8_t(std::clamp(x3, -128, 127)))) << 16 |
                      uint32_t(uint8_t(int8_t(std::clamp(y3, -128, 127)))) << 24;
    }
    tiles.cut = ours ? m3::TileSrc::Cut{0, 64, 112, 328, 128} : m3::TileSrc::Cut{};
    // the car select's course badge (layer 1, 40x40 at 376,16: its 5x5 tiles) with a Scud course grafted
    w.map_badge = -1;
    if (scud_hook.racing() >= 0 && !scud_hook.unseen() && board.ram[0x105005] == 0x0d) {
        bool up = false;
        for (int r = 2; r < 7 && !up; r++)
            for (int c = 47; c < 52 && !up; c++) {
                const uint8_t* t = board.tile_ram.data() + 1 * 0x2000 + (r * 64 + c) * 2;
                const unsigned v = unsigned(t[0]) << 8 | t[1];
                up = v != 0 && v != 0x0020 && v != 0x2000;
            }
        if (up) w.map_badge = scud_hook.racing() * 2 + (scud_hook.mirror ? 1 : 0);
    }
    w.bowling = scud_hook.racing() == m3::bowling::COURSE && !scud_hook.staff_roll(board) ? bowling.hud() : m3::bowling::Hud{};
    w.bowling.mirror = scud_hook.mirrored(board);
    w.bowling.hits_on = scud_hook.racing() == m3::bowling::COURSE && scud_hook.special_now(board) == 2 && scud_hook.race_shown(board);   // the tank's hit counters
    if (w.bowling.hits_on) { std::copy(scud_hook.sp.hits, scud_hook.sp.hits + 3, w.bowling.hits); w.bowling.hit_art = hit_art; }
}

// ---- the picture
// our course select: the lit course's photo behind Daytona's select (its
// checker and turning car hidden), changed with the lit card
int Module::layers_key(int mode) {
    return mode == app::SCREEN && size_t(course_select.course) < 5 && !course_photo[course_select.course].empty() ? course_select.course : -1;
}

void Module::below(const app::FrameExtra*, const m3::Scene* sc, uint32_t* px, int layer_w, int mode) {
    if (const m3::RaceExtras* rs = sc ? m3::race_extras(*sc) : nullptr; rs && rs->pack) m3::draw_sky(*rs->pack, rs->sky_x, *sc, px, layer_w);   // SB's sky (the pack's)
    if (sc) m3::film_bar_sides(*sc, px, layer_w);   // the staff roll, wide
    const int photo = layers_key(mode);
    if (photo >= 0) {   // where the layers leave it clear; wide: scaled to the width, cropped top and bottom
        const uint32_t* ph = course_photo[photo].data();
        const int W = m3::TileGen::W, H = m3::TileGen::H;
        for (int y = 0; y < H; y++) {
            const int sy = std::clamp(H / 2 + (y - H / 2) * W / layer_w, 0, H - 1);
            uint32_t* row = px + size_t(y) * size_t(layer_w);
            for (int x = 0; x < layer_w; x++)
                if (!(row[x] >> 24)) row[x] = ph[size_t(sy) * size_t(W) + size_t(std::min(x * W / layer_w, W - 1))] | 0xff000000u;
        }
    }
}

void Module::above(const app::FrameExtra* fx, uint32_t* px, int layer_w) {
    const Extra& f = static_cast<const Extra&>(*fx);
    if (f.map_badge < 0) return;
    // Scud's map over Daytona's badge (128 -> 40, a box filter)
    std::lock_guard<std::mutex> lm(course_map_mutex);
    const std::vector<uint32_t>& mp = course_map[f.map_badge >> 1];
    const int x0 = 376 + (layer_w - m3::TileGen::W) / 2, y0 = 16;
    if (mp.empty()) return;
    for (int y = 0; y < 40; y++)
        for (int x = 0; x < 40; x++) {
            const int sx0 = x * 128 / 40, sx1 = (x + 1) * 128 / 40, sy0 = y * 128 / 40, sy1 = (y + 1) * 128 / 40;
            unsigned r = 0, g = 0, b = 0, n = 0;
            for (int sy = sy0; sy < sy1; sy++)
                for (int sx = sx0; sx < sx1; sx++) {
                    const uint32_t c = mp[size_t(sy) * 128 + size_t(f.map_badge & 1 ? 127 - sx : sx)];
                    r += c & 255; g += c >> 8 & 255; b += c >> 16 & 255; n++;
                }
            px[size_t(y0 + y) * size_t(layer_w) + size_t(x0 + x)] = 0xff000000u | (b / n) << 16 | (g / n) << 8 | (r / n);
        }
}

const uint32_t* Module::overlay(const app::FrameExtra* fx, int layer_w) {
    const Extra& f = static_cast<const Extra&>(*fx);
    if (!f.bowling.shown()) return nullptr;
    overlay_px.assign(size_t(layer_w) * 384, 0);
    m3::bowling::draw_hud(f.bowling, overlay_px.data(), layer_w);
    return overlay_px.data();
}

// sheet pages 2-3: the newest scene's pack (a Scud course's), else the dome's
const void* Module::graft_sheets(const m3::Scene* sc, const uint16_t* pages[2], std::shared_ptr<const void>& hold) {
    const m3::RaceExtras* rs = sc ? m3::race_extras(*sc) : nullptr;
    const m3::DomePack* want = rs && rs->pack ? rs->pack : dome_ready ? &dome : nullptr;
    if (!want) return nullptr;
    pages[0] = want->mem.texture_ram[0].data();
    pages[1] = want->mem.texture_ram[1].data();
    hold = rs ? rs->pack_hold : nullptr;   // the renderer may read the sheets again (kept alive)
    return want;
}

} // namespace cab
