// Cab603's tests without any game (our code, MIT): Cab603's own parts on the
// core, checked with no ROM so CI can run them on every push (TECHNICAL 18
// "The tests"); the core's are core603_tests.cpp.
//   cab603_tests          every test (CTest runs this)
//   cab603_tests NAME     one test: settings, arcade_look, link, course_select, select_clock, far_cars, clock_rings, signs
#include "test_main.h"
#include "net/link.h"
#include "core/ui/settings.h"
#include "games/cab_rows.h"
#include "games/cab_settings.h"
#include "core/ui/logo.h"
#include "core/ui/game_font.h"
#include "core/ui/title_picture.h"
#include "games/cab_prepare.h"
#include "games/scud/course_select.h"
#include "games/scud/scud_signs.h"
#include "games/daytona/d2_patches.h"
#include "games/daytona/dome.h"
#include <array>
#include <atomic>
#include <cstring>
#include <fstream>
#include <thread>

// ---------------------------------------------------------------- settings

// Cab603's own lines (games/cab_settings.h) through the core's file
// the sound test: its lists, and the page's rows stepping and asking
static void test_sound_test() {
    int all[cab::SOUND_GAMES] = {};
    for (int g = 0; g < cab::SOUND_GAMES; g++)
        for (const auto& b : cab::sound_groups(g)) {
            const int n = cab::sound_count(b);
            CHECK(n > 0);
            CHECK(cab::sound_number(b, 0) >= 0 && cab::sound_number(b, n - 1) < 128);
            CHECK_EQ(cab::sound_number(b, n), -1);
            all[g] += n;
        }
    CHECK_EQ(all[cab::SOUND_D2], 608);
    CHECK_EQ(all[cab::SOUND_SCUD], 157);
    cab::Options o;
    cab::Asks a;
    cab::Rows r(o, a);
    r.sound.have[cab::SOUND_D2] = true;
    ui::PageMove mv;
    r.activate("dayto2pe", cab::Rows::SOUND_TEST, -1, 1, mv);
    CHECK_EQ(mv.open, int(cab::Rows::PAGE_SOUND));
    CHECK(!r.sound.open());
    std::vector<ui::GameRow> rows;
    r.page_rows(cab::Rows::PAGE_SOUND, rows);
    CHECK(r.sound.open());   // drawn: open
    for (const auto& row : rows) {
        CHECK(row.label != "Game");   // one game only: no choice of it
        if (row.label != "Music") continue;
        CHECK(row.press);
        r.activate("dayto2pe", row.id, -1, -1, mv);   // left from 1: the last
        CHECK(r.value_text("dayto2pe", row.id, -1) == "18 / 18");
        const uint64_t was = r.sound.tune;
        r.activate("dayto2pe", row.id, -1, 0, mv);
        CHECK(r.sound.tune != was && (r.sound.tune & 0xFFFF) == 18);
        const uint64_t once = r.sound.tune;
        r.activate("dayto2pe", row.id, -1, 0, mv);
        CHECK(r.sound.tune != once);   // the same again: played again
    }
    r.sound.have[cab::SOUND_SCUD] = true;
    r.page_rows(cab::Rows::PAGE_SOUND, rows);
    CHECK(rows[0].label == "Game");
}

static void test_settings() {
    const std::string path = (temp_dir() / "settings.ini").string();
    ui::Settings a;
    a.volume = 33; a.game_set = "scudplus";
    cab::Options ao;
    ao.car_shadow = 2; ao.reflections = true; ao.wet_road = true; ao.headlights = true; ao.full_sun = false; ao.window_glare = false; ao.beginner = 1; ao.scud_courses = true; ao.scud_rolling = true; ao.menu_music = 5;
    ao.link_port = 9300; ao.link_address = "192.168.1.20";
    ao.game_known = true; ao.game.difficulty = 3; ao.game.laps[1] = 7; ao.game.coin_setting = 27;
    ao.scud_known = true; ao.scud.country = 2; ao.scud.laps[m3::ScudSettings::SB] = 9;
    CHECK(a.save(path, &ao));
    ui::Settings b;
    cab::Options bo;
    CHECK(b.load(path, &bo));
    CHECK_EQ(bo.car_shadow, 2); CHECK(bo.reflections); CHECK(!cab::Options().reflections); CHECK(bo.wet_road); CHECK(!cab::Options().wet_road); CHECK(bo.headlights); CHECK(!cab::Options().headlights); CHECK(!bo.full_sun); CHECK(!bo.window_glare); CHECK(cab::Options().window_glare); CHECK(cab::Options().full_sun); CHECK_EQ(bo.beginner, 1); CHECK(bo.scud_courses); CHECK(bo.scud_rolling);
    CHECK_EQ(bo.menu_music, 5); CHECK_EQ(bo.link_port, 9300); CHECK(bo.link_address == "192.168.1.20");
    CHECK_EQ(b.volume, 33); CHECK(b.game_set == "scudplus");
    CHECK(bo.game_known); CHECK_EQ(bo.game.difficulty, 3); CHECK_EQ(bo.game.laps[1], 7); CHECK(bo.game.free_play());
    CHECK(bo.scud_known); CHECK_EQ(bo.scud.country, 2); CHECK_EQ(bo.scud.laps[m3::ScudSettings::SB], 9);
    {   // Quality: Cab603's defaults are Medium's; a level set stands at it; Custom put back
        cab::Options q; cab::Asks asks; cab::Rows r(q, asks);
        CHECK(r.quality_is(2));
        q.reflections = q.wet_road = q.headlights = true; CHECK(r.quality_is(2)); q.reflections = q.wet_road = q.headlights = false;   // (in no level)
        for (const char* set : {"dayto2pe", "scudplus"}) {   // Reflections, Wet road, Headlights: rows where there are Daytona's cars
            std::vector<ui::GameRow> rows; int n = 0;
            r.rows(ui::GameRows::Slot::Display, set, {}, rows);
            for (const ui::GameRow& row : rows) n += row.label == std::string("Reflections") || row.label == std::string("Wet road") || row.label == std::string("Headlights") || row.label == std::string("Full sunlight") || row.label == std::string("Window glare");
            CHECK_EQ(n, strcmp(set, "scudplus") ? 5 : 0);
        }
        {   // Reset to defaults: the Settings page's rows, not Game options or linked play
            cab::Options o = bo; cab::Rows w(o, asks);
            w.reset_settings();
            CHECK_EQ(o.car_shadow, 0); CHECK(!o.reflections); CHECK(!o.wet_road); CHECK(!o.headlights); CHECK(o.full_sun); CHECK(o.window_glare); CHECK_EQ(o.menu_music, 18); CHECK(w.quality_is(2));
            CHECK_EQ(o.beginner, 1); CHECK(o.scud_courses); CHECK(o.scud_rolling); CHECK_EQ(o.link_port, 9300); CHECK_EQ(o.game.difficulty, 3); CHECK_EQ(o.scud.country, 2);
        }
        q.car_shadow = 1; q.flame_light = false;
        r.keep_quality();
        for (int l = 0; l < ui::Settings::QUALITY_COUNT; l++) { r.set_quality(l); CHECK(r.quality_is(l)); }
        r.restore_quality();
        CHECK_EQ(q.car_shadow, 1); CHECK(q.baked_light); CHECK(!q.flame_light);
    }
    // without the game's lines the core skips them and keeps its own
    ui::Settings e;
    CHECK(e.load(path)); CHECK_EQ(e.volume, 33);
}

// ---------------------------------------------------------------- linked play

static void test_link() {
    const int port = 39000 + int(std::random_device{}() % 2000);
    net::NetLink host;
    std::string err;
    CHECK(host.host(port, "dayto2pe", err));
    if (!err.empty()) { fprintf(stderr, "  link: %s\n", err.c_str()); return; }
    host.timeout_ms = 3000;

    // a PC with another game is turned away
    {
        net::NetLink other; std::string e2; bool joined = false;
        std::thread t([&] { joined = other.join("127.0.0.1", port, "scudplus", e2); });
        std::string he; host.take(3000, he);
        t.join();
        CHECK(!joined); CHECK(!e2.empty());
        CHECK_EQ(host.joined(), 1);
    }

    net::NetLink guest;
    guest.timeout_ms = 3000;
    std::string gerr; bool joined = false;
    std::thread t([&] { joined = guest.join("127.0.0.1", port, "dayto2pe", gerr); });
    std::string he;
    CHECK(host.take(3000, he));
    t.join();
    CHECK(joined);
    CHECK_EQ(host.joined(), 2);
    const std::vector<uint8_t> rec = {1, 2, 3, 250};
    CHECK(host.start(rec, he));
    bool started = false;
    for (int i = 0; i < 30 && !started; i++) started = guest.wait_start(100, gerr);
    CHECK(started);
    CHECK(guest.settings == rec);
    CHECK_EQ(host.own(), 1); CHECK_EQ(guest.own(), 2);
    CHECK_EQ(host.count(), 2); CHECK_EQ(guest.count(), 2);

    // lock-step: every frame both get both states and blocks
    constexpr int B = m3::LinkPort::BLOCK;
    std::atomic<int> bad{0};
    auto side = [&](net::NetLink& l, uint8_t me) {
        std::vector<uint8_t> block(B), blocks(2 * B), states(2);
        for (uint32_t fr = 0; fr < 50; fr++) {
            std::fill(block.begin(), block.end(), uint8_t(me * 16 + fr));
            if (!l.exchange(fr, uint8_t(me + fr), block.data(), states.data(), blocks.data())) { bad++; return; }
            for (int cab = 0; cab < 2; cab++)
                if (states[cab] != uint8_t(cab + 1 + fr) || blocks[cab * B] != uint8_t((cab + 1) * 16 + fr) ||
                    blocks[cab * B + B - 1] != uint8_t((cab + 1) * 16 + fr)) bad++;
        }
    };
    std::thread tg(side, std::ref(guest), uint8_t(2));
    side(host, 1);
    tg.join();
    CHECK_EQ(bad.load(), 0);

    // the guest leaves: the host's next frame says the link is lost
    guest.close_all();
    std::vector<uint8_t> block(B), blocks(2 * B), states(2);
    CHECK(!host.exchange(50, 0, block.data(), states.data(), blocks.data()));
}

// ---------------------------------------------------------------- the arcade looks

// Cab603's values as they were in the core before (core split step 5c1)
static void test_arcade_look() {
    cab::register_arcade_looks();
    CHECK(ui::logo_frame("dayto2pe") == 4400 && ui::logo_frame("daytona2") == 4400 && ui::logo_frame("scudplus") == 4300);
    CHECK(ui::logo_version("dayto2pe") == 1 && ui::logo_version("daytona2") == 1 && ui::logo_version("scudplus") == 2);
    CHECK(ui::logo_is_3d("dayto2pe") && ui::logo_is_3d("daytona2") && !ui::logo_is_3d("scudplus"));
    CHECK(ui::game_font_base("dayto2pe") == 0x1e60 && ui::game_font_base("scudplus") == 0x0130 && !ui::has_game_font("daytona2"));
    CHECK(ui::title_frame("dayto2pe") == 1990 && ui::title_frame("scudplus") == 1970 && ui::title_frame("daytona2") == 0);
    CHECK(ui::title_centre_x("dayto2pe") == 0.568f && ui::title_centre_x("scudplus") == 0.5f);
    CHECK(!ui::title_plain("dayto2pe") && ui::title_plain("scudplus"));
}

// ---------------------------------------------------------------- our course select

// a press carried over from the screen before picks nothing (the maintainer's
// report, 2026-12-22): the cards up first, then a quiet moment
// Daytona's select timer: a leftover countdown is not taken for it (recorded
// after a race: 405, 404 .. 404, 0, then the select's 570)
static void test_far_cars() {   // the far cars (d2_patches.h): only the words expected are changed, once, and all or none
    auto put_f = [](std::vector<uint8_t>& r, uint32_t at, float v) { uint32_t u; memcpy(&u, &v, 4); m3::d2patch::put(r, 0x600000 + at, u); };
    const struct { const char* set; uint32_t first, second, draw, draw2, sight, level; } sets[] = {
        {"dayto2pe", 0xC50D8, 0xC5100, 0x41CFC, 0x42288, 0x55AB4, 0x429A8}, {"daytona2", 0xB378C, 0xB37A0, 0x415A4, 0x41A30, 0x5CABC, 0x41F84}};
    for (const auto& at : sets) {
        const char* set = at.set;
        std::vector<uint8_t> rom(0x700000);
        const float steps[4] = {40, 80, 160, 240};
        for (uint32_t i = 0; i < 4; i++) put_f(rom, at.first + 4 * i, steps[i]);
        for (uint32_t i = 0; i < 5; i++) m3::d2patch::put(rom, 0x600000 + at.second + 4 * i, 3000);
        const std::pair<uint32_t, uint32_t> code[] = {{at.draw, 0x2E120004}, {at.draw + 4, 0x2D920003}, {at.draw + 8, 0x2D120002},
                                                      {at.draw2, 0x8A5F0108}, {at.sight, 0x2C080000},
                                                      {at.level, 0x41820048}, {at.level + 0x24, 0xFC127000}, {at.level + 0x28, 0x40800020},
                                                      {at.level + 0x2C, 0x3AD60001}, {at.level + 0x30, 0xFC127800}, {at.level + 0x34, 0x40800014}};
        for (const auto& [a, w] : code) m3::d2patch::put(rom, 0x600000 + a, w);
        std::vector<uint8_t> other = rom, moved = rom;
        CHECK(m3::d2_patch_far_cars(set, rom) == m3::FAR_CARS_WORDS);
        CHECK(m3::d2patch::word(rom, 0x600000 + at.first + 8) == 0x43700000u);    // 240.0
        CHECK(m3::d2patch::word(rom, 0x600000 + at.second + 16) == 30000u);
        CHECK(m3::d2patch::word(rom, 0x600000 + at.first + 12) == 0x44480000u);   // 800.0
        CHECK(m3::d2patch::word(rom, 0x600000 + at.draw) == 0x3A400004u);         // every car drawn: level 4
        CHECK(m3::d2patch::word(rom, 0x600000 + at.sight) == 0x2C080001u);        // level 1 is out of sight too
        const std::vector<uint8_t> once = rom;
        CHECK(m3::d2_patch_far_cars(set, rom) == m3::FAR_CARS_WORDS && rom == once);
        put_f(other, at.first + 8, 161);   // another program: left alone
        const std::vector<uint8_t> was = other;
        CHECK(m3::d2_patch_far_cars(set, other) == 0 && other == was);
        m3::d2patch::put(moved, 0x600000 + at.sight, 0x2C080002);
        const std::vector<uint8_t> before = moved;
        CHECK(m3::d2_patch_far_cars(set, moved) == 0 && moved == before);
    }
    std::vector<uint8_t> scud(0x700000);
    CHECK(m3::d2_patch_far_cars("scudplus", scud) == 0);
}

// Scud's roadside signs (games/scud/scud_signs.h): one on a flat road, a car
// through it, a car beside it
static void test_signs() {
    namespace sg = m3::signs;
    CHECK(sg::read({}, 0, 0, 0).places.empty());   // no ROM: none
    sg::Layout l;
    sg::Kind k;
    k.node = 1; k.sound = 0xa01124;
    k.inertia[0] = 0.5f; k.inertia[1] = 1.2f; k.inertia[2] = 1.7f;
    k.bounce = 0.2f; k.friction = 0.4f; k.middle[1] = 1;
    for (float x : {-1.9f, 1.9f}) for (float y : {-1.0f, 1.0f}) for (float z : {-0.5f, 0.5f}) k.points.push_back({x, y, z});
    k.touch = k.points;
    for (float x : {-1.0f, 0.0f, 1.0f}) for (float y : {-0.5f, 0.0f}) k.touch.push_back({x, y, 0});
    l.kinds = {k};
    l.places = {{0, {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}}};
    l.ground = {{{-900, 900, 900, -900}, {-900, -900, 900, 900}, {0, 0, 0, 0}}};
    auto drive = [&](float x, sg::Game& g) {   // 40 units a second along -z, 15 s; the sounds
        std::vector<uint32_t> sounds;
        for (int f = 0; f < 860; f++) {
            sg::Car c{{x, 0, 20 - 40 * f / 57.5f}, {0, 0, -1}, {0, 1, 0}, {1, 0, 0}, {0, 0, -40}};
            g.step(l, {c}, sounds);
        }
        return sounds;
    };
    sg::Game g;
    g.reset(l);
    CHECK(drive(6, g).empty());        // past it: still standing
    CHECK(g.bodies[0].asleep && g.bodies[0].rot[4] == 1);
    const auto heard = drive(0, g);    // through it
    CHECK(!heard.empty() && heard[0] == 0xa01124);
    const sg::Body& s = g.bodies[0];
    CHECK(s.asleep && !s.gone);        // it has come to rest,
    CHECK(s.at[2] < -5 && s.at[2] > -300);   // thrown ahead
    CHECK(s.at[1] > 0 && s.at[1] < 2.3f);    // on the road
    std::vector<m3::bowling::Object> o;
    g.objects(l, o);
    CHECK(o.size() == 1 && o[0].node == 1 && o[0].has_home && o[0].home[2] == 0);
    g.reset(l);
    CHECK(g.bodies[0].at[1] == 1 && g.bodies[0].at[2] == 0);
}

static void test_clock_rings() {   // a Scud pack's rings of poses (dome.h): by phase and place, whole ones only
    std::vector<std::vector<uint32_t>> at;
    std::vector<std::array<float, 3>> places;
    // `period` poses at x, pose k in the samples s with s % period == k, in view for two stretches
    auto ring = [&](uint32_t period, float x, uint32_t from, uint32_t skip = UINT32_MAX) {
        const uint32_t first = uint32_t(at.size());
        for (uint32_t k = 0; k < period; k++) {
            std::vector<uint32_t> v;
            for (uint32_t s = from; s < from + 12 * period; s++) if (s % period == k && k != skip) v.push_back(s);
            for (uint32_t s = from + 5000; s < from + 5000 + 12 * period; s++) if (s % period == k && k != skip) v.push_back(s);
            at.push_back(v); places.push_back({x, 0, 0});
        }
        return first;
    };
    const uint32_t water = ring(9, 0, 100), below = ring(9, 1, 100), flag = ring(64, 0.1f, 333);
    ring(16, 50, 100, 3);   // a pose never seen: not whole
    at.push_back({10, 42, 74, 107, 140, 173, 207, 239, 272}); places.push_back({90, 0, 0});   // no steady phase
    const auto rings = m3::clock_rings(at, [&](uint32_t i) { return places[i].data(); });
    CHECK(rings.size() == 3);
    if (rings.size() != 3) return;
    CHECK(rings[0].size() == 9 && rings[1].size() == 9 && rings[2].size() == 64);
    for (uint32_t k = 0; k < 9; k++) CHECK(rings[0][k] == water + k && rings[1][k] == below + k);   // in step as recorded
    for (uint32_t k = 0; k < 64; k++) CHECK(rings[2][k] == flag + k);
}

static void test_select_clock() {
    cab::SelectClock c;
    for (const uint32_t t : {405u, 404u, 404u, 404u, 0u, 0u, 570u}) CHECK(!c.step(t));
    CHECK(c.step(569)); CHECK(c.step(568)); CHECK(c.step(0));
    c.open();   // the next select: the last one's end forgotten
    for (const uint32_t t : {30u, 29u, 28u, 0u, 570u}) CHECK(!c.step(t));
    CHECK(c.step(569));
    c.open();   // loaded straight from a longer leftover
    for (const uint32_t t : {2280u, 2279u, 570u}) CHECK(!c.step(t));
    CHECK(c.step(569));
}

static void test_course_select() {
    cab::Options opt;
    cab::Asks asks;
    cab::CourseSelect cs(opt, asks);
    float t = 0;
    const float dt = 1.0f / 60;
    auto frames = [&](int n, bool accept_each) {
        for (int i = 0; i < n; i++) {
            ui::Input in;
            if (accept_each) in.nav.push_back(ui::Nav::Accept);
            cs.update(in, t += dt, dt);
        }
        return cs.course_held;
    };
    cs.open(1e6f);
    cs.select_anim.box = false;
    CHECK(!frames(60, false));
    CHECK(!frames(2, true));             // the cards not up
    cs.select_anim.box = true;
    CHECK(!frames(120, true));           // pressed over and over
    CHECK(!frames(10, false));
    CHECK(!frames(2, true));             // too soon after the last
    CHECK(!frames(30, false));
    CHECK(frames(2, true));              // a press of its own
    CHECK(asks.take() == cab::Ask::CourseChosen);
    cs.open(1.0f);                       // the time running out picks all the same
    CHECK(frames(70, true));
}

int main(int argc, char** argv) {
    return run_tests(argc, argv, {
        {"sound_test", test_sound_test},
        {"settings", test_settings},
        {"arcade_look", test_arcade_look},
        {"link", test_link},
        {"course_select", test_course_select},
        {"select_clock", test_select_clock},
        {"far_cars", test_far_cars},
        {"clock_rings", test_clock_rings},
        {"signs", test_signs},
    });
}
