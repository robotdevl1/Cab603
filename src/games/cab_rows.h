// Cab603's rows in the core's menus (core split steps 5c2, 5c3; TECHNICAL 18):
// Settings' Car shadow, Baked light, Flame light and Menu music, the Game
// options pages of Daytona USA 2 and Scud Race Plus (with Beginner course and
// Scud start), the main menu's Game (Daytona USA 2, Scud Race Plus,
// Daytona USA 2 + Scud) and its Courses pop-up, and the Link play pages
// (Link play, the lobby; cab_link_pages.cpp). The front end asks for them
// through ui::GameRows; the values live in cab::Options (cab_settings.h).
// Our code (MIT).
#pragma once
#include "core/ui/frontend.h"
#include "cab_settings.h"
#include "cab_asks.h"
#include "cab_sound_test.h"

namespace cab {

// The link's lobby as the menus show it; the program fills it every frame
struct LinkView {
    int role = 0;                  // 0 none, 1 hosting, 2 connecting, 3 joined (waiting for the host)
    int joined = 0;                // hosting: the PCs in the race, this one too
    struct Host { std::string address; int port = 0, joined = 0; std::string version, why_not; };   // why_not: empty when it can be joined
    std::vector<Host> hosts;       // races heard on the network
    std::string status;            // the lobby's line
};

class Rows : public ui::GameRows {
public:
    Rows(Options& o, Asks& a) : opt(o), asks(a) {}
    enum Page { PAGE_LINK, PAGE_LOBBY, PAGE_SOUND };
    static constexpr int SOUND_TEST = 200;   // Settings' row that opens the sound test; its page's ids follow (cab_sound_test.cpp)
    void rows(Slot slot, const std::string& set, const ui::GameList& games, std::vector<ui::GameRow>& out) const override;
    int rows_key(const std::string& set, const ui::GameList& games) const override;
    std::string value_text(const std::string& set, int id, int action) const override;
    bool toggle(const std::string& set, int id) const override;
    ui::Request activate(const std::string& set, int id, int action, int dir, ui::PageMove& move) override;
    void set_quality(int level) override;
    bool quality_is(int level) const override;
    void reset_settings() override { opt.reset_settings(); }
    void keep_quality() override { kept = {opt.car_shadow, opt.baked_light, opt.flame_light}; }
    void restore_quality() override { opt.car_shadow = kept.car_shadow; opt.baked_light = kept.baked_light; opt.flame_light = kept.flame_light; }
    bool free_play(const std::string& set) const override;
    std::vector<ui::GameChoice> choices(const ui::GameList& games) const override;
    int chosen(const std::string& set, const ui::GameList& games) const override;
    void choose(const ui::GameChoice& c) override;
    ui::AskText ask_text(const ui::GameChoice& c) const override;
    ui::Request ask_accept(const ui::GameChoice& c) override;
    ui::GameNames names(const std::string& set) const override;
    int page_count() const override { return 3; }
    ui::GamePage page(int p) const override;
    void page_rows(int p, std::vector<ui::GameRow>& out) override;
    ui::Request page_back(int p) override;
    void page_shown(int p) override;
    std::string* edit_text(int id) override;
    int course_laps(int course) const;   // a Scud course's laps (Scud's index)

    // Scud Race's courses not made yet: Daytona USA 2 + Scud asks first (the
    // pop-up, OK / Cancel); minutes: the estimate shown (cab::Module::prep_looked sets them)
    bool scud_needs_prep = false;
    int scud_prep_minutes = 5;
    // linked play: the lobby (filled by cab::Module, cab_link.cpp), why the last link ended
    // or failed (Link play's first line), LinkJoin's target
    LinkView link;
    std::string notice;
    std::string join_address;
    SoundTest sound;               // what the sound test's page asked, for the game thread
    int join_port = 0;

    // Settings' Quality: Cab603's rows at each level (ui::Settings::QUALITIES, Lowest .. Highest)
    struct Quality { int car_shadow; bool baked_light, flame_light; };

private:
    Quality kept{};                 // a player's Custom, to step back to
    // the sound test's page (cab_sound_test.cpp): whose sounds, and each game's numbers
    void sound_page(std::vector<ui::GameRow>& v);
    std::string sound_value(int id) const;
    ui::Request sound_activate(const std::string& set, int id, int dir, ui::PageMove& move);
    int sound_game = SOUND_D2, sound_tune[SOUND_GAMES] = {}, sound_group[SOUND_GAMES] = {}, sound_effect[SOUND_GAMES] = {};
    ui::Request link_activate(int id, int action, ui::PageMove& move);
    Options& opt;
    Asks& asks;
    int free_play_off = 1;          // the coin setting to go back to when free play is turned off (Daytona 2)
    int scud_free_play_off = 1;     // the same for Scud Race Plus
};

} // namespace cab
