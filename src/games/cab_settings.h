// Cab603's own lines in settings.ini (core split step 5a): the games' options
// (the dome, Scud's courses, the light toggles, the menu tunes), linked play's
// port and address, and the arcade's operator settings for Daytona USA 2 and
// Scud Race Plus (written into their EEPROMs, d2_eeprom.h). The core's
// ui::Settings reads and writes them through ui::GameLines. Our code (MIT).
#pragma once
#include "core/ui/settings.h"
#include "daytona/d2_eeprom.h"
#include <string>

namespace cab {

struct Options : ui::GameLines {
    int beginner = 0;          // BEGINNER's scenery: 0 outdoor (PE's), 1 the dome (Battle on the Edge's; needs daytona2.zip)
    bool scud_courses = false; // the course select: Daytona 2's own, or Scud Race's (ours, grafted in BEGINNER's slot; needs scudplus)
    bool scud_rolling = false; // Scud's courses: false each its own start (MEDIUM, EXPERT standing, as in Scud), true all rolling
    bool baked_light = true;   // light along the track on Scud's courses (RaceState::baked_light)
    bool flame_light = true;   // Scud's torches light what is near them (RaceState::flame_light)
    int car_shadow = 0;        // 0 the arcade's, 1 live, 2 live, high (RaceState::car_shadow)
    bool reflections = false;  // the course in the cars' paint and glass (RaceState::reflections); in no Quality level
    bool headlights = false;   // the cars' lamps on Scud's courses, where it is dark (RaceState::headlights); in no Quality level
    bool window_glare = true;  // Daytona 2's car windows with the sky's shine (RaceState::window_glare); in no Quality level
    bool full_sun = true;      // Daytona 2's sunlight past white, as the board (RaceState::full_sun); in no Quality level
    bool wet_road = false;     // the road mirrors what stands over it (RaceState::wet_road); in no Quality level
    int menu_music = 18;       // the music board's tune behind the menus (MENU_TUNES), 0 none; 18 by default (the maintainer's choice, 2026-12-04)
    int scud_menu_music = 1;   // Scud Race Plus's (its DSBZ80's music 1-9), 0 none
    int link_port = 9178;      // linked play: TCP (the beacon on link_port + 1, UDP)
    std::string link_address;  // the host last joined by its address
    // the arcade's operator settings (its TEST menu's GAME and COIN
    // ASSIGNMENTS), written into the board's EEPROM before it powers on;
    // game_known false: none in the file yet (taken from the EEPROM)
    m3::D2Settings game;
    bool game_known = false;
    // Scud Race Plus's (d2_eeprom.h); scud_known false: none in the file yet (from its EEPROM)
    m3::ScudSettings scud;
    bool scud_known = false;

    void reset_settings();   // its rows on the Settings page (Rows' display_rows and sound_rows) as a new player has them
    bool load_line(const char* key, const std::string& text, int v) override;
    void save_lines(FILE* f) const override;
};

} // namespace cab
