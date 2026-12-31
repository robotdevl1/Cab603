// Cab603's app::GameModule: its identity, its set-up and the main thread's
// hooks (our course select's flow, the requests of its rows). The game
// thread's and the picture's: cab_race.cpp; linked play: cab_link.cpp.
// Moved out of main.cpp (core split step 6b; TECHNICAL 18). Our code (MIT).
#include "cab_module.h"
#include "cab_prepare.h"
#include "core/board/model3.h"
#include "core/board/romset_import.h"
#include "core/platform/fs.h"
#include "core/platform/threads.h"
#include "core/ui/canvas.h"
#include "core/ui/frontend.h"
#include "core/ui/logo.h"
#include "core/ui/prepare.h"
#include "core/ui/settings.h"
#include "core/video/tilegen.h"
#include "daytona/d2_board.h"
#include "daytona/hud_spread.h"
#include "scud/course_pictures.h"
#include "../version.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace cab {

// static: the loader's and the Preparer's threads may outlive the program's end
m3::DomePack Module::dome;
std::atomic<bool> Module::dome_ready{false};
std::atomic<bool> Module::pictures_new{false};
m3::Dsb2 Module::menu_dsb;
m3::DsbZ80 Module::menu_dsbz;

Module::Module() {}

std::string Module::version() const { return cab603_version(); }

ui::ProgramText Module::program_text() const {
    ui::ProgramText p;
    p.name = name();
    p.version = version();
    p.tagline = "a native port of the 1998 arcade game";
    p.arcade_tag = "A NATIVE PORT  SEGA";
    p.caption = "Daytona USA 2: Power Edition (Model 3, 1998)";
    p.credits = {
        {ui::CAPTION, "THE GAME", true},
        {ui::BODY, "Daytona USA 2: Power Edition  © SEGA 1994, 1998.  Scud Race Plus  © SEGA 1996, 1997", false},
        {ui::SMALL, "The program, the music and the logo you see come from your own ROMs, translated on your machine.", false},
        {ui::CAPTION, "THIS PORT", true},
        {ui::BODY, "Cab603: our own PowerPC interpreter and recompiler, Model 3 board, Real3D,", false},
        {ui::BODY, "SCSP and DSB2 sound and front end, drawn with Vulkan, with SDL3 for the window, sound and controls.", false},
    };
    p.program = "cab603";
    p.headless = "cab603_headless";
    p.roms_help = "Add games from your zips: Battle on the Edge (its dome for the beginner course), Scud Race Plus.";
    p.effects_help = "The sound board: the announcer, tyres, crashes, the other cars.";
    p.voice_help = "Daytona 2's pit crew: the countdown, the calls in the race. The middle is twice the arcade's level, a quarter is the arcade's own.";
    p.engine_help = "Your own car's engine, against the other effects.";
    p.zips = "dayto2pe.zip; daytona2.zip; scudplus.zip with scud.zip";
    p.zip_names = "dayto2pe, daytona2, scudplus, scud";
    p.app_id = "org.cab603.app";
    return p;
}

std::vector<app::GameSet> Module::sets() const {
    return {{"dayto2pe", "Daytona USA 2"}, {"scudplus", "Scud Race Plus"}};
}

std::vector<std::string> Module::prepare_sets() const { return {"dayto2pe", "scudplus", "daytona2"}; }

// tools/romsets.json (MAME 0.289's tables, core/tools/dev/mame_romsets.py), built in by CMake
extern "C" { extern const unsigned char romsets_json[]; extern const size_t romsets_json_size; }
std::string Module::romsets() const { return std::string((const char*)romsets_json, romsets_json_size); }

std::string Module::window_title(const std::string& set) const {
    return std::string("Cab603  \xc2\xb7  ") + (set == "scudplus" ? "Scud Race Plus" : "Daytona USA 2");
}

std::string Module::roms_title(const std::string& set) const {
    return set == "dayto2pe" ? "Daytona USA 2: Power Edition (dayto2pe.zip)" : set == "daytona2" ? "Battle on the Edge, its dome (daytona2.zip)"
         : set == "scudplus" ? "Scud Race Plus (scudplus.zip and scud.zip)" : m3::roms::description(set);
}

std::string Module::roms_hint(const std::string& set) const { return set == "scudplus" ? " (scud.zip?)" : ""; }

std::string Module::usage() const {
    return "   [--drive F]  (tests: our autopilot steers player 1 along AI line 0 from frame F)\n";
}

bool Module::arg(const std::string& a, const std::function<std::string()>& next) {
    if (a == "--drive") { drive_from = strtoull(next().c_str(), nullptr, 0); return true; }
    if (a == "--race") { race_from = strtoull(next().c_str(), nullptr, 0); return true; }
    return false;
}

void Module::register_looks() { register_arcade_looks(); }

std::unique_ptr<m3::WideLayout> Module::wide_layout() { return std::make_unique<m3::HudSpread>(); }   // the race HUD and the selects (hud_spread.h)

void Module::render_flags() {
    race_state.car_shadow = opts.car_shadow;   // read by the scene thread's next walk
    race_state.reflections = opts.reflections;   // (as car_shadow)
    race_state.wet_road = opts.wet_road;
    race_state.full_sun = opts.full_sun;
    race_state.window_glare = opts.window_glare;
    race_state.headlights = opts.headlights;
    race_state.baked_light = opts.baked_light;   // (as car_shadow)
    race_state.flame_light = opts.flame_light;
}

void Module::attach(m3::Model3& board) { m3::d2_attach(board); }   // Cab603's hooks (d2_board.h)

// each game's EEPROM and backup RAM in <save>/<set>/ (those of before, in <save>/, are Daytona 2's)
void Module::save_moved(const std::string& save) {
    std::string pe = save + "/dayto2pe";
    FILE* had = fopen((pe + "/eeprom.bin").c_str(), "rb");
    if (had) { fclose(had); return; }
    plat::make_dir(pe);
    // copied, not moved: cab603_headless --save reads the folder itself
    for (const char* n : {"eeprom.bin", "backup.bin"})
        if (FILE* in = fopen((save + "/" + n).c_str(), "rb")) {
            if (FILE* out = fopen((pe + "/" + n).c_str(), "wb")) {
                char buf[65536];
                for (size_t k; (k = fread(buf, 1, sizeof buf, in)) > 0;) fwrite(buf, 1, k, out);
                fclose(out);
            }
            fclose(in);
        }
}

// ---- what is made from the ROMs after the import, in one go (TECHNICAL
// 16, "One preparing step"): the dome, Scud's courses once accepted
void Module::prepare(app::Shell& shell) {
    sh = &shell;
    dome_vrom = sh->data_root + "/daytona2/vrom.bin";
    scud_packs = new m3::SceneryPacks(sh->data_root + "/scudplus");
    dome.fill_flipbook_holes = true;   // (both loads below are the dome's: TECHNICAL 15 "The waterfall goes out")
    const std::string vrom = dome_vrom;
    add_prepare_jobs(sh->prep, sh->data_root, *scud_packs, {
        [vrom](std::string& e) { return dome.load(m3::dome_pack_path(), vrom, e); },
        []() { dome_ready = true; },
        []() { pictures_new = true; }});
    // M3_SCUD_COURSE=N (developer): course N every time, no screen
    const char* scud_env = getenv("M3_SCUD_COURSE");
    scud_course_dev = scud_env && isdigit((unsigned char)scud_env[0]) ? atoi(scud_env) : -1;
}

// Scud's courses when the Courses option is on
std::vector<std::string> Module::prepare_tags() {
    std::vector<std::string> tags;
    if (scud_course_dev < 0 && opts.scud_courses && sh->have_set("scudplus")) tags.push_back(SCUD_COURSES);
    return tags;
}

void Module::prep_looked() {
    static const bool ask_test = getenv("M3_UI_ASK") != nullptr;   // tests: the Courses pop-up as if Scud's packs were missing
    game_rows.scud_needs_prep = sh->have_set("scudplus") && (ask_test || sh->prep.missing(SCUD_COURSES));
    const int rounds = (m3::SceneryPacks::COURSES + m3::SceneryPacks::makers() - 1) / m3::SceneryPacks::makers();
    game_rows.scud_prep_minutes = std::max(1, (rounds * 75 + 59) / 60);   // ~75 s a pack here
}

// Scud's course pictures for our course select (photos 0-4, cards 5-9),
// made from the player's scudplus the first time they are wanted
void Module::load_course_pictures() {
    auto map_square = [](const ui::Canvas::Picture& cd) {   // the card's map band (rows 40-168, the frame's columns left out)
        std::vector<uint32_t> o;
        if (cd.w != 88 || cd.h != 184) return o;
        o.assign(128 * 128, 0xffffffffu);
        for (int y = 0; y < 128; y++)
            for (int x = 3; x < 85; x++) o[size_t(y) * 128 + size_t(x - 3 + 23)] = cd.rgba[size_t(40 + y) * 88 + size_t(x)] | 0xff000000u;
        return o;
    };
    std::vector<ui::Canvas::Picture> pics(10);
    const std::string d = sh->data_root + "/scudplus";
    for (int n = 0; n < 5; n++) {
        ui::Canvas::Picture& ph = pics[size_t(n)];
        ui::Canvas::Picture& cd = pics[size_t(5 + n)];
        if (!ui::load_png(ui::course_photo_path(d, n), ph.rgba, ph.w, ph.h)) ph = {};
        if (!ui::load_png(ui::course_card_path(d, n), cd.rgba, cd.w, cd.h)) cd = {};
        course_photo[n] = ph.w == m3::TileGen::W && ph.h == m3::TileGen::H ? ph.rgba : std::vector<uint32_t>{};
        std::lock_guard<std::mutex> l(course_map_mutex);
        course_map[n] = map_square(cd);
    }
    sh->canvas.set_pictures(std::move(pics));
    sh->layout();
}

// the pictures and packs, made once when Scud's courses are first wanted
void Module::want_scud_courses() {
    if (scud_made || !sh->have_set("scudplus")) return;
    scud_made = true;
    if (ui::course_pictures_made(sh->data_root + "/scudplus")) load_course_pictures();
    sh->prep_add();              // the pictures and packs missing (the Courses option on)
    if (scud_course_dev >= 0) {  // the developer's fixed course: without the option
        sh->prep.add({}, {SCUD_COURSES});
        scud_packs->make_missing();
    }
}

// the arcade's settings: Daytona 2's and Scud Race Plus's, each at its own places (d2_eeprom.h)
void Module::arcade_settings(m3::Model3& board) {
    if (board.cfg.set == "scudplus") {
        if (scud_known) m3::scud_set_settings(board.eeprom, scud_arcade);
        else if ((scud_known = m3::scud_get_settings(board.eeprom, scud_arcade))) {   // the first time: free play (our default)
            scud_arcade.coin_setting = m3::ScudSettings::FREE_PLAY;
            m3::scud_set_settings(board.eeprom, scud_arcade);
        }
    } else if (board.cfg.set == "dayto2pe" || board.cfg.set == "daytona2") {
        if (arcade_known) m3::d2_set_settings(board.eeprom, arcade);
        else if ((arcade_known = m3::d2_get_settings(board.eeprom, arcade))) {   // the first time: free play (our default)
            arcade.coin_setting = m3::D2Settings::FREE_PLAY;
            m3::d2_set_settings(board.eeprom, arcade);
        }
    }
}

void Module::arcade_to_menu() {   // what the EEPROM held, once, into the menu's settings
    if (arcade_known && !opts.game_known) { opts.game = arcade; opts.game_known = true; }
    if (scud_known && !opts.scud_known) { opts.scud = scud_arcade; opts.scud_known = true; }
}

// a saved LINK ID other than SINGLE: SINGLE again (our linked play sets
// its own and never saves it; a save that held MASTER waited for linked
// cabinets at every start: Scud Race Plus's first start once took
// Daytona 2's EEPROM, see Model3::load_nvram)
void Module::single_again(m3::Model3& board) {
    if (m3::d2ee::valid(board.eeprom) && m3::d2ee::get(board.eeprom, m3::d2ee::REC + m3::d2ee::LINK_ID) != 0) {
        printf("%s: LINK ID %d saved: SINGLE again\n", board.cfg.set.c_str(), m3::d2ee::get(board.eeprom, m3::d2ee::REC + m3::d2ee::LINK_ID));
        m3::d2ee::set_link_id(board.eeprom, 0);
        board.power_on();
    }
}

void Module::eeprom_in(m3::Model3& board, bool first) {
    single_again(board);   // (a link's MASTER / SLAVE: set at link_start, never saved)
    std::lock_guard<std::mutex> l(arcade_mu);
    arcade_settings(board);
    if (first) arcade_to_menu();
}

void Module::menu_volumes() {
    menu_dsb.volume = sh->board.dsb.volume;
    menu_dsbz.volume = sh->board.dsb.volume;
}

void Module::board_ready() {
    // the menu's music: a second music board of our own, playing one of the
    // ROM's tunes (on the game thread: the 68000 core is shared, TECHNICAL.md 6);
    // Scud Race Plus's: its own music board (the DSBZ80), when its ROMs are made
    have_menu_dsb = menu_dsb.load(sh->data_root + "/dayto2pe");
    have_menu_dsbz = menu_dsbz.load(sh->data_root + "/scudplus");
    menu_tune = opts.menu_music;
    menu_tune_scud = opts.scud_menu_music;
    menu_volumes();
    game_rows.sound.have[SOUND_D2] = have_menu_dsb;
    game_rows.sound.have[SOUND_SCUD] = have_menu_dsbz;
    // the dome (TECHNICAL.md 12): Battle on the Edge's BEGINNER scenery, from a
    // pack made from the player's daytona2 ROMs once (the Preparer), loaded here
    if (m3::DomePack::current(m3::dome_pack_path())) {
        FILE* v = fopen(dome_vrom.c_str(), "rb");
        if (v) {
            fclose(v);
            const std::string vrom = dome_vrom;
            dome_thread = std::thread([vrom]() {
                plat::name_thread("dome loader");
                std::string e;
                if (dome.load(m3::dome_pack_path(), vrom, e)) dome_ready = true;
                else fprintf(stderr, "the dome: %s\n", e.c_str());
            });
        }
    }
    // a Scud Race course in BEGINNER's slot (stage 11 B): chosen at Daytona's
    // course select (Game options > Courses: our select screen; the
    // developer's M3_SCUD_COURSE=0..4 a fixed course), grafted in memory,
    // Daytona's select passed on BEGINNER
    scud_courses = scud_course_dev < 0 && opts.scud_courses && sh->have_set("scudplus");
    scud_rolling = opts.scud_rolling;
    mirror_dev = getenv("M3_MIRROR") != nullptr;
    if (scud_courses || scud_course_dev >= 0) want_scud_courses();
}

void Module::stop() {
    if (dome_thread.joinable()) dome_thread.detach();   // still making the pack: it stops with the program (a .tmp file left)
}

// ---- the main thread, each frame
void Module::frame_start(double now) {
    // the board stopped at Daytona's course select: our own over it
    if (sh->mode == app::GAME && scud_ask == 1) {
        course_select.open(1e6f);   // timed by Daytona's own select (below)
        scud_waiting = -1;
        sh->show_screen(&course_select);
        printf("our course select: up at %.1f s\n", now);
    }
    const bool screen = sh->mode == app::SCREEN;
    // Daytona's select timer, run by the board under ours: picked when it ends
    if (screen && !course_select.course_held && scud_waiting < 0) {
        const int t = scud_timer;
        course_select.courses_left(t < 0 ? 1e6f : float(t) / float(m3::Model3::FRAME_HZ));
    }
    if (screen) {
        const uint32_t v = select_anim;
        course_select.select_anim = {(v & 1) != 0, (v & 2) != 0, (v & 4) != 0, int(int8_t(v >> 8)), int(int8_t(v >> 16)), int(int8_t(v >> 24))};
    }
    // our select chosen: the course's scenery pack first (made once from
    // Scud's ROMs, ~1 min; the board stays stopped meanwhile), so a race
    // never starts in Daytona's BEGINNER scenery
    if (screen && scud_waiting >= 0) {
        const int n = scud_waiting;
        const bool ready = scud_packs->pack(n) != nullptr || scud_packs->state(n) == m3::SceneryPacks::FAILED;
        if (ready) {
            if (course_select.course_preparing >= 0) printf("our course select: course %d's scenery ready\n", n);
            course_select.course_preparing = -1;
            scud_waiting = -1;
            scud_chosen = n;
            scud_mirror = course_select.course_mirror;
            scud_passing = true;
            scud_ask = 2;
            scud_held_at = now;   // ours over Daytona's "course decided" until its car select (below)
        } else if (course_select.course_held) {
            int making_k = -1;   // the pack the worker is on: this one, or another first
            for (int k = 0; k < m3::SceneryPacks::COURSES; k++)
                if (scud_packs->state(k) == m3::SceneryPacks::MAKING) making_k = k;
            course_select.preparing_other = making_k >= 0 && making_k != n;
            course_select.course_preparing = making_k >= 0 ? scud_packs->progress(making_k) : std::max(0.0f, course_select.course_preparing);
        }
    }
    // then the game once Daytona's own select is passed ("course decided" under ours, ~1.5 s; 10 s at most)
    if (screen && course_select.course_held && scud_waiting < 0 && ((scud_ask == 0 && !scud_passing) || now - scud_held_at > 10)) {
        course_select.course_held = false;
        sh->enter_game();
    }
    if (pictures_new.exchange(false)) load_course_pictures();
}

bool Module::frame_input(double) {
    if (!frame_link()) return false;
    sh->fe.pause_note = link_phase == 2 ? "THE LINKED RACE GOES ON" : "";
    return true;
}

// our course select: the cabinet's wheel (and a pad's left stick bound
// to the steering) lights the course at its place, as Daytona's own
// select reads the wheel (CourseSelect::course_wheel; the maintainer,
// 2026-12-15); the accelerator picks. A D-pad steps through the
// menus' own stepping, not here too (the maintainer, 2026-12-10:
// stepping and place together skipped a course)
void Module::screen_input(float wheel, bool go, bool st, bool pad_sideways, ui::Input& in) {
    if (!pad_sideways) course_select.course_wheel(wheel);
    if (go) in.nav.push_back(ui::Nav::Accept);
    // START (the pad's Start or START's key): held, the next pick is
    // mirrored (Scud's "reverse": START held while the accelerator
    // picks), the cards' maps mirrored at once (no wait: the maintainer,
    // 2026-12-09); START never picks by itself (the maintainer,
    // 2026-12-09: only the accelerator, Enter or A do)
    course_select.course_start = course_select.course_start_shown = st;
}

void Module::request(double now) {
    switch (asks.take()) {
    case Ask::CourseChosen:
        printf("our course select: Scud Race's %d%s at %.1f s\n", course_select.course, course_select.course_mirror ? ", mirrored" : "", now);
        scud_packs->want(course_select.course);   // made first if missing: the race waits for it (frame_start)
        scud_waiting = course_select.course;
        break;
    case Ask::ScudAccept:           // the Courses pop-up's OK (Daytona USA 2 + Scud): Scud's courses made now
        scud_courses = scud_course_dev < 0 && sh->have_set("scudplus");
        sh->save_settings();
        if (sh->fe.game != sh->cur_set) sh->change_game();   // chosen with Scud Race Plus's board running
        want_scud_courses();
        sh->prep_view(now);
        if (!sh->fe.prep.done) sh->fe.show_prepare(false);
        break;
    case Ask::LinkHost: lobby.host(opts.link_port, sh->cur_set); break;   // a failure shows on the next frame
    case Ask::LinkJoin:
        lobby.join(game_rows.join_address, game_rows.join_port > 0 ? game_rows.join_port : opts.link_port, sh->cur_set);
        sh->save_settings();   // the address typed
        break;
    case Ask::LinkLeave: lobby.leave(); break;
    case Ask::LinkStart:
        if ((lobby.state == net::Lobby::HOSTING && lobby.joined() >= 2) || lobby.state == net::Lobby::READY) {
            link_host = lobby.state == net::Lobby::HOSTING;
            lobby.handed_over();
            link_phase = 1;
            sh->restart = true;   // the board powers on again, linked
            sh->enter_game();
        } else {
            lobby.leave();
            game_rows.notice = "The race could not start: the other PCs left.";
            sh->fe.show_page(Rows::PAGE_LINK);
        }
        break;
    case Ask::None: break;
    }
}

void Module::settings_changed() {
    menu_tune = opts.menu_music;
    menu_tune_scud = opts.scud_menu_music;
    menu_volumes();
    scud_courses = scud_course_dev < 0 && opts.scud_courses && sh->have_set("scudplus");
    scud_rolling = opts.scud_rolling;
    if (scud_courses) want_scud_courses();
}

void Module::arcade_changed() {
    std::lock_guard<std::mutex> l(arcade_mu);
    arcade = opts.game;
    arcade_known = opts.game_known;
    scud_arcade = opts.scud;
    scud_known = opts.scud_known;
}

void Module::game_chosen() {
    scud_courses = scud_course_dev < 0 && opts.scud_courses && sh->have_set("scudplus");   // Daytona USA 2 + Scud
    if (scud_courses) want_scud_courses();
}

void Module::game_changed() {
    std::lock_guard<std::mutex> l(arcade_mu);
    arcade_to_menu();
}

void Module::quit_to_menu() {
    if (link_phase == 2) link_phase = 3;   // the others see the link lost
}

} // namespace cab
