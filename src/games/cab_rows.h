// Cab603's rows in the core's menus (core split step 5c2; TECHNICAL 18):
// Settings' Car shadow, Baked light, Flame light and Menu music, the Game
// options pages of Daytona USA 2 and Scud Race Plus (with Beginner course and
// Scud start), and the main menu's Game (Daytona USA 2, Scud Race Plus,
// Daytona USA 2 + Scud). The front end asks for them through ui::GameRows;
// the values live in cab::Options (cab_settings.h). Our code (MIT).
#pragma once
#include "../core/ui/frontend.h"
#include "cab_settings.h"

namespace cab {

class Rows : public ui::GameRows {
public:
    explicit Rows(Options& o) : opt(o) {}
    void rows(Slot slot, const std::string& set, const ui::GameList& games, std::vector<ui::GameRow>& out) const override;
    int rows_key(const std::string& set, const ui::GameList& games) const override;
    std::string value_text(const std::string& set, int id, int action) const override;
    bool toggle(const std::string& set, int id) const override;
    ui::Request activate(const std::string& set, int id, int action, int dir) override;
    bool free_play(const std::string& set) const override;
    std::vector<ui::GameChoice> choices(const ui::GameList& games) const override;
    int chosen(const std::string& set, const ui::GameList& games) const override;
    void choose(const ui::GameChoice& c) override;
    std::string& link_address() override { return opt.link_address; }
    int link_port() const override { return opt.link_port; }
    int course_laps(int course) const override;

private:
    Options& opt;
    int free_play_off = 1;          // the coin setting to go back to when free play is turned off (Daytona 2)
    int scud_free_play_off = 1;     // the same for Scud Race Plus
};

} // namespace cab
