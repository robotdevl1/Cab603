// Cab603 on the core's window (core split step 6b; TECHNICAL 18): its
// app::GameModule. Daytona USA 2 (with Battle on the Edge's dome, Scud Race's
// courses through our course select, SUPER BEGINNER's bowling) and Scud Race
// Plus; the menus' music boards; linked play. Its hooks: cab_module.cpp (the
// identity, the set-up, the main thread's), cab_race.cpp (the game thread's
// and the picture's), cab_link.cpp (the lobby, the link at a restart).
// Our code (MIT).
#pragma once
#include "core/app/game_module.h"
#include "core/sound/dsb2.h"
#include "core/sound/dsbz80.h"
#include "cab_asks.h"
#include "cab_headless.h"
#include "cab_rows.h"
#include "cab_settings.h"
#include "daytona/d2_eeprom.h"
#include "daytona/dome.h"
#include "daytona/race_extras.h"
#include "scud/course_select.h"
#include "scud/scenery_packs.h"
#include "scud/scud_bowling.h"
#include "scud/scud_signs.h"
#include "scud/scud_graft.h"
#include "../net/lobby.h"
#include <atomic>
#include <mutex>
#include <thread>

namespace cab {

class Module : public app::GameModule {
public:
    Module();

    std::string name() const override { return "Cab603"; }
    std::string version() const override;
    ui::ProgramText program_text() const override;
    std::vector<app::GameSet> sets() const override;
    std::vector<std::string> prepare_sets() const override;
    std::string romsets() const override;
    std::string window_title(const std::string& set) const override;
    std::string roms_title(const std::string& set) const override;
    std::string roms_hint(const std::string& set) const override;
    std::string usage() const override;
    bool arg(const std::string& a, const std::function<std::string()>& next) override;
    app::HeadlessGame* headless() override { return &headless_part; }

    void register_looks() override;
    ui::GameLines* lines() override { return &opts; }
    ui::GameRows* rows() override { return &game_rows; }
    std::unique_ptr<m3::WideLayout> wide_layout() override;
    void render_flags() override;
    void prepare(app::Shell&) override;
    std::vector<std::string> prepare_tags() override;
    void prep_looked() override;
    void attach(m3::Model3&) override;
    void save_moved(const std::string& save) override;
    void board_ready() override;
    void stop() override;

    app::Link link() const override { return app::Link(link_phase.load()); }
    bool before_restart(m3::Model3&) override;
    void set_loaded(m3::Model3&) override;
    void eeprom_in(m3::Model3&, bool first) override;
    void link_start(m3::Model3&) override;
    void music(int mode) override;
    bool hold(m3::Model3&) override;
    bool booted(m3::Model3&) override;
    bool fast(m3::Model3&) override;
    void inputs(m3::Model3&) override;
    void after_frame(m3::Model3&) override;
    void scene(m3::Model3&, m3::Scene&) override;
    std::string slow_status(m3::Model3&) override;
    void numbers(m3::Model3&, app::GameNumbers&) override;
    std::string dump_state(m3::Model3&) override;
    void dump(FILE*, m3::Model3&, const m3::Scene*) override;
    bool audio(m3::Model3&, int mode) override;
    void sheets(m3::Model3&, app::SheetCopy&, bool tex_changed) override;
    std::unique_ptr<app::FrameExtra> new_extra() override;
    void publish(m3::Model3&, m3::TileMem&, app::FrameExtra*) override;

    int layers_key(int mode) override;
    void below(const app::FrameExtra*, const m3::Scene*, uint32_t* px, int width, int mode) override;
    void above(const app::FrameExtra*, uint32_t* px, int width) override;
    const uint32_t* overlay(const app::FrameExtra*, int width) override;
    const void* graft_sheets(const m3::Scene*, const uint16_t* pages[2], std::shared_ptr<const void>& hold) override;

    void frame_start(double now) override;
    bool frame_input(double now) override;
    void screen_input(float wheel, bool go, bool start, bool pad_sideways, ui::Input&) override;
    void request(double now) override;
    void settings_changed() override;
    void arcade_changed() override;
    void game_chosen() override;
    void game_changed() override;
    void quit_to_menu() override;
    bool pad_racing() override { return board_racing; }
    bool pad_selecting() override { return board_selecting; }
    int next_view() override { return board_next_view; }

private:
    // what a frame carries to the picture besides the scene and tiles
    struct Extra : app::FrameExtra {
        m3::bowling::Hud bowling;   // SB's bowling overlay (off elsewhere)
        int map_badge = -1;         // the car select's course badge up with a Scud course grafted: course x 2 + mirrored (drawn over it)
    };

    app::Shell* sh = nullptr;
    // process-lived (static): the loader's and the Preparer's threads may outlive the program's end
    static m3::DomePack dome;               // the dome (TECHNICAL.md 12): BotE's BEGINNER scenery
    static std::atomic<bool> dome_ready;
    static std::atomic<bool> pictures_new;  // Scud's course pictures written (loaded on the main thread)
    static m3::Dsb2 menu_dsb;               // the menus' music boards
    static m3::DsbZ80 menu_dsbz;
    Options opts;                   // Cab603's own lines in settings.ini (cab_settings.h)
    Asks asks;                      // what Cab603's rows, pages and select asked (a ui::Request::Game)
    Rows game_rows{opts, asks};     // Cab603's rows in the menus (cab_rows.h)
    CourseSelect course_select{opts, asks};   // our course select over Daytona's (scud/course_select.h)
    m3::RaceState race_state;       // Daytona's additions to the scene walk, kept from picture to picture (race_extras.h)
    uint64_t drive_from = 0;        // --drive F (tests): m3::drive steers player 1 from frame F
    uint64_t race_from = 0;         // --race F: the racing driver (racer.h) from frame F: wheel, gas and brake
    Headless headless_part;         // its part of cab603_headless (cab_headless.h)

    // ---- made from the ROMs (TECHNICAL 16, "One preparing step")
    std::string dome_vrom;
    m3::SceneryPacks* scud_packs = nullptr;   // Scud Race's courses' scenery packs (never freed: makers' threads)
    int scud_course_dev = -1;       // M3_SCUD_COURSE=N (developer): course N every time, no screen
    // Scud's course photos (496x384): our course select's background, put
    // under Daytona's 3D in the below layer (TECHNICAL 15)
    std::vector<uint32_t> course_photo[5];
    // their cards' map bands centred on white in 128x128: Scud's course map
    // in place of Daytona's on its "course decided" and the car select's
    // badge (TECHNICAL 15 "Scud's map on Daytona's course decided and car
    // select"); read by both threads
    std::vector<uint32_t> course_map[5];
    std::mutex course_map_mutex;
    bool scud_made = false;         // the pictures and packs, made once when Scud's courses are first wanted
    void load_course_pictures();
    void want_scud_courses();

    // ---- the arcade's settings: the menu's into the EEPROM, or the
    // EEPROM's into the menu (the game thread works from its own copy,
    // handed over under arcade_mu); Daytona 2's and Scud Race Plus's (d2_eeprom.h)
    m3::D2Settings arcade;
    bool arcade_known = false;
    m3::ScudSettings scud_arcade;
    bool scud_known = false;
    std::mutex arcade_mu;
    void arcade_settings(m3::Model3&);
    void arcade_to_menu();
    void single_again(m3::Model3&);

    // ---- linked play (stage 10, TECHNICAL 13): the lobby is the main
    // thread's; once the race starts, its link is the game thread's (set up
    // and taken down at the board's restart)
    net::Lobby lobby;
    std::atomic<int> link_phase{0};   // app::Link: 0 none, 1 to start, 2 linked, 3 to end
    std::atomic<bool> link_lost_seen{false}, link_start_failed{false};
    std::string link_fail;            // why the start failed (the game thread's, read after link_start_failed)
    bool link_host = false;
    bool link_starting = false;       // (game thread) this restart starts the link
    bool frame_link();                // frame_input's: the lobby's news; the link lost or not started

    // ---- the menu's music: a second music board of our own, playing one
    // of the ROM's tunes (on the game thread: the 68000 core is shared,
    // TECHNICAL.md 6); Scud Race Plus's its own (the DSBZ80)
    bool have_menu_dsb = false, have_menu_dsbz = false;
    std::atomic<int> menu_tune{0}, menu_tune_scud{0};
    int tune_playing = 0;             // (game thread) the menu's (0x100 + n: Scud's board)
    std::vector<int16_t> tune_buf;
    bool carried = false;             // (game thread) the carried tune was on
    bool carrying(int m);
    std::shared_ptr<struct SoundPlayer> player;   // (game thread) the sound test's
    bool sound_test(bool may);        // its page is open: it plays (cab_sound_test.cpp)
    void menu_volumes();

    // ---- the dome (TECHNICAL.md 12) and Scud's courses in Daytona (stage 11 B)
    std::thread dome_thread;
    m3::DomeChoice dome_choice;     // VIEW held on the course select: the other scenery for that game
    m3::scud_graft::Hook scud_hook;
    m3::signs::Game signs;          // Scud's roadside signs (scud_signs.h), on the game thread
    m3::bowling::Game bowling;      // SUPER BEGINNER's pins (scud_bowling.h), on the game thread
    std::shared_ptr<const std::vector<uint32_t>> hit_art;   // the tank's hit counters' row (SB's pack)
    std::atomic<bool> scud_courses{false};   // the Courses option (read by the game thread at Daytona's select)
    std::atomic<bool> scud_rolling{false};
    // our select's hand-over: 0 nothing; 1 the game thread stopped the board
    // at Daytona's select (only it sets 1, from 0); 2 the main thread picked
    // scud_chosen (only it sets 2, from 1); the game thread takes it (to 0)
    std::atomic<int> scud_ask{0};
    // while ours is up: Daytona's select timer as the board left it (frames
    // left before the board holds, SelectClock::HOLD_AT short of Daytona's own 0); -1 not yet running
    std::atomic<int> scud_timer{-1};
    // PE's select's intro as our cards follow it (TECHNICAL 15 "Scud's cards
    // drop in with PE's"): which of PE's card parts its layers hold (bit 0 the
    // headers, layer 2 tile rows 9-15; bit 1 the maps, layer 3 rows 16-31;
    // bit 2 the panel's box, layer 2 rows 40-46), layer 2's x shift (bits
    // 8-15), layer 3's x (16-23) and y (24-31), signed pixels the content moves
    std::atomic<uint32_t> select_anim{7};
    SelectClock select_clock;       // (game thread) Daytona's timer, once it runs (it is loaded after the select's intro)
    // the board is on a select screen (PE: game mode 0x0d; Scud: 0x104005 0x11; course / car /
    // transmission): there the pad's Start is the cabinet's START held, not
    // the pause menu (Scud's reverse and special cars; the Scud extras plan)
    std::atomic<bool> board_selecting{false};
    std::atomic<bool> board_racing{false};   // a race (PE, BotE: game mode 0x105005 0x0e-0x11; Scud: 0x104005 0x13-0x15): the pad's Start pauses at once
    std::atomic<int> board_next_view{-1};    // the VIEW button Change view presses next in a race (after_frame); -1: the core's own count
    std::atomic<int> scud_chosen{0};
    std::atomic<bool> scud_mirror{false};   // ... picked with START held: that race mirrored (Scud's "reverse")
    bool mirror_dev = false;        // tests: M3_SCUD_COURSE's race mirrored (M3_MIRROR)
    // Daytona's select being passed under our black screen (set here with the
    // choice, cleared by the game thread when PE's mode leaves its select)
    std::atomic<bool> scud_passing{false};
    double scud_held_at = 0;
    int scud_waiting = -1;          // our select's pick, its scenery pack not loaded yet (main thread)
    std::vector<uint8_t> scud_crom; // Scud's program ROM, read when first wanted
    std::vector<float> toy_last, lift_last, player_last;   // (game thread) the cars' places and lifts at the last picture
    int map_patched = -1;           // (game thread) the course map in our sheet copy
    bool making = false;            // (game thread) a Scud pack being made (looked at every 60 frames)
    int photo_drawn = -1;           // (picture) the course photo in the below layer
    std::vector<uint32_t> overlay_px;   // (picture) SB's bowling: ours, spread apart from the game's banners
    bool our_select() const { return (scud_hook.asking || scud_hook.unseen()) && scud_course_dev < 0; }
};

} // namespace cab
