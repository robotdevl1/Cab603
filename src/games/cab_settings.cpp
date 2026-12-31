// Cab603's own lines in settings.ini (see cab_settings.h).
#include "cab_settings.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace cab {

// one of Scud Race Plus's lines (after "scud_"); false: not one of them
static bool scud_key(const char* k, int v, m3::ScudSettings& s) {
    using S = m3::ScudSettings;
    auto laps = [&](int c) { s.laps[c] = std::clamp(v, S::LAPS_MIN[c], S::LAPS_MAX); return true; };
    if (!strcmp(k, "country")) s.country = std::clamp(v, 0, 2);
    else if (!strcmp(k, "difficulty")) s.difficulty = std::clamp(v, 0, 3);
    else if (!strcmp(k, "game_mode")) s.game_mode = std::clamp(v, 0, 2);
    else if (!strcmp(k, "laps_super_beginner")) return laps(S::SB);
    else if (!strcmp(k, "laps_beginner_day")) return laps(S::BD);
    else if (!strcmp(k, "laps_beginner_night")) return laps(S::BN);
    else if (!strcmp(k, "laps_medium")) return laps(S::MEDIUM);
    else if (!strcmp(k, "laps_expert")) return laps(S::EXPERT);
    else if (!strcmp(k, "attract_sound")) s.advertise = v != 0;
    else if (!strcmp(k, "coin_setting")) s.coin_setting = std::clamp(v, 1, 27);
    else return false;
    return true;
}

void Options::reset_settings() {
    const Options d;
    baked_light = d.baked_light; flame_light = d.flame_light; car_shadow = d.car_shadow;
    reflections = d.reflections; headlights = d.headlights; full_sun = d.full_sun; window_glare = d.window_glare; wet_road = d.wet_road;
    menu_music = d.menu_music; scud_menu_music = d.scud_menu_music;
}

bool Options::load_line(const char* key, const std::string& sv, int v) {
    if (!strcmp(key, "car_shadow")) car_shadow = std::clamp(v, 0, 2);   // (up to v0.1.19 1 was the arcade's patch under the player's car too: live now)
    else if (!strcmp(key, "reflections")) reflections = v != 0;
    else if (!strcmp(key, "wet_road")) wet_road = v != 0;
    else if (!strcmp(key, "full_sun")) full_sun = v != 0;
    else if (!strcmp(key, "window_glare")) window_glare = v != 0;
    else if (!strcmp(key, "headlights")) headlights = v != 0;
    else if (!strcmp(key, "baked_light")) baked_light = v != 0;
    else if (!strcmp(key, "flame_light")) flame_light = v != 0;
    else if (!strcmp(key, "beginner")) beginner = v ? 1 : 0;
    else if (!strcmp(key, "scud_courses")) scud_courses = v != 0;
    else if (!strcmp(key, "scud_start")) scud_rolling = v != 0;
    else if (!strcmp(key, "menu_music")) menu_music = std::clamp(v, 0, 0x12);
    else if (!strcmp(key, "scud_menu_music")) scud_menu_music = std::clamp(v, 0, 9);
    else if (!strcmp(key, "link_port")) link_port = std::clamp(v, 1024, 65534);
    else if (!strcmp(key, "link_address")) link_address = sv.substr(0, 63);
    else if (!strncmp(key, "scud_", 5) && scud_key(key + 5, v, scud)) scud_known = true;
    else if (!strcmp(key, "difficulty")) { game.difficulty = std::clamp(v, 0, 3); game_known = true; }
    else if (!strcmp(key, "game_mode")) { game.game_mode = std::clamp(v, 0, 6); game_known = true; }
    else if (!strcmp(key, "laps_beginner")) { game.laps[0] = std::clamp(v, 8, 16); game_known = true; }
    else if (!strcmp(key, "laps_advanced")) { game.laps[1] = std::clamp(v, 4, 12); game_known = true; }
    else if (!strcmp(key, "laps_expert")) { game.laps[2] = std::clamp(v, 2, 8); game_known = true; }
    else if (!strcmp(key, "vocal")) { game.vocal = v ? 1 : 0; game_known = true; }
    else if (!strcmp(key, "country")) { game.country = std::clamp(v, 0, 4); game_known = true; }
    else if (!strcmp(key, "attract_sound")) { game.advertise = v != 0; game_known = true; }
    else if (!strcmp(key, "coin_setting")) { game.coin_setting = std::clamp(v, 1, 27); game_known = true; }
    else return false;
    return true;
}

void Options::save_lines(FILE* f) const {
    fprintf(f, "# BEGINNER's scenery: 0 outdoor, 1 the dome (Battle on the Edge's)\nbeginner = %d\n", beginner);
    fprintf(f, "# with game = dayto2pe: 1 = the main menu's Game \"Daytona USA 2 + Scud\" (Scud Race's courses on our select; needs scudplus)\nscud_courses = %d\n", scud_courses);
    fprintf(f, "# Scud's courses' start: 0 each its own (MEDIUM and EXPERT standing), 1 all rolling\nscud_start = %d\n", scud_rolling);
    fprintf(f, "# the cars' shadows: 0 the arcade's (none under yours), 1 live, 2 live, high\ncar_shadow = %d\n", car_shadow);
    fprintf(f, "# 1 the course mirrored in the cars' paint and glass, 0 the arcade's\nreflections = %d\n", reflections);
    fprintf(f, "# Daytona USA 2: 1 the sun as bright as the arcade's, 0 held back (darker roads, as up to v0.4.0-beta.1)\nfull_sun = %d\n", full_sun);
    fprintf(f, "# Daytona USA 2: 1 the sky shines on the cars' windows, 0 rivals' windows plain and a clearer windscreen from inside\nwindow_glare = %d\n", window_glare);
    fprintf(f, "# 1 the road wet: it mirrors the cars, the walls and the sky, 0 the arcade's\nwet_road = %d\n", wet_road);
    fprintf(f, "# 1 the cars' headlights light the dark parts of Scud Race's courses (with baked_light), 0 the arcade's\nheadlights = %d\n", headlights);
    fprintf(f, "# Scud Race's courses: 1 the cars darken in tunnels and under bridges (light baked with the course), 0 the arcade's light everywhere\nbaked_light = %d\n", baked_light);
    fprintf(f, "# Scud Race's courses: 1 the torches light the cars and walls near them, 0 the arcade's light\nflame_light = %d\n", flame_light);
    fprintf(f, "# the music board's tune behind the menus (0 none, 1-18 its tunes)\nmenu_music = %d\n", menu_music);
    fprintf(f, "# Scud Race Plus's menu tune (0 none, 1-9 its music board's)\nscud_menu_music = %d\n", scud_menu_music);
    fprintf(f, "# linked play: the TCP port (the host's beacon on the next one, UDP) and the address last joined\nlink_port = %d\nlink_address = %s\n", link_port, link_address.c_str());
    if (game_known) {
        fprintf(f, "# the arcade's own settings (written into its EEPROM when the board starts)\n"
                   "# difficulty 0 easy .. 3 hardest; game_mode 0 normal (sprint), 1 grand prix, 2..6 100..500 miles;\n"
                   "# vocal 1 Mitsuyoshi, 0 Dennis; coin_setting 1..26 (the TEST menu's #), 27 free play;\n"
                   "# country 0 international, 1 Japan, 2 USA, 3 export, 4 Australia\n");
        fprintf(f, "difficulty = %d\ngame_mode = %d\nlaps_beginner = %d\nlaps_advanced = %d\nlaps_expert = %d\n"
                   "vocal = %d\nattract_sound = %d\ncoin_setting = %d\n", game.difficulty, game.game_mode, game.laps[0],
                game.laps[1], game.laps[2], game.vocal, game.advertise, game.coin_setting);
        fprintf(f, "country = %d\n", game.country);
    }
    if (scud_known) {
        const m3::ScudSettings& c = scud;
        fprintf(f, "# Scud Race Plus's own settings (into its EEPROM when the board starts): country 0 Japan,\n"
                   "# 1 USA, 2 export; difficulty 0 easy .. 3 hardest; game_mode 0 normal (sprint), 1 grand prix,\n"
                   "# 2 endurance; laps (outside Japan, normal mode) each from the game's default to 9;\n"
                   "# coin_setting 1..26 (the TEST menu's #), 27 free play\n");
        fprintf(f, "scud_country = %d\nscud_difficulty = %d\nscud_game_mode = %d\nscud_laps_super_beginner = %d\n"
                   "scud_laps_beginner_day = %d\nscud_laps_beginner_night = %d\nscud_laps_medium = %d\nscud_laps_expert = %d\n"
                   "scud_attract_sound = %d\nscud_coin_setting = %d\n", c.country, c.difficulty, c.game_mode,
                c.laps[c.SB], c.laps[c.BD], c.laps[c.BN], c.laps[c.MEDIUM], c.laps[c.EXPERT], c.advertise, c.coin_setting);
    }
}

} // namespace cab
