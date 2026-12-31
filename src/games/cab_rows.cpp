// Cab603's rows in the core's menus (see cab_rows.h).
#include "cab_rows.h"
#include <algorithm>
#include <cstdio>

namespace cab {

namespace {
using ui::GameRow;
using ui::Request;

// (the link pages' ids: cab_link_pages.cpp, from LINK_IDS on)
enum Id { FULL_SUN, WINDOW_GLARE, CAR_SHADOW, REFLECTIONS, WET_ROAD, HEADLIGHTS, BAKED_LIGHT, FLAME_LIGHT, MENU_MUSIC, BEGINNER, SCUD_START,
          GAME_MODE, LAPS, DIFFICULTY, FREE_PLAY, VOCAL, COUNTRY, ATTRACT_SOUND, SCUD_COUNTRY, SCUD_LAPS };
const int BACK = -1;   // the page's Back (ui::GameRow)
const int LINK_IDS = 100, LINK_PLAY = LINK_IDS;   // the main menu's Link play (cab_link_pages.cpp)

bool scud(const std::string& set) { return set == "scudplus"; }
bool have(const ui::GameList& games, const char* set) {
    for (auto& g : games) if (g.first == set) return true;
    return false;
}

// Scud Race Plus's music (its DSBZ80's AF 6F n) where the game plays it, as far as known
const char* scud_tune_name(int t) {
    switch (t) {
    case 1: return "Medium";
    case 2: return "Beginner night";
    case 3: return "Beginner day";
    case 4: return "Super beginner";
    case 5: return "Expert";
    case 6: return "Selects";
    }
    return nullptr;
}

const char* const GAME_BOTH = "Daytona USA 2 + Scud";   // the main menu's Game: Daytona with Scud's courses
// the Game row's text for each game (lines kept by wrap)
const char* const GAME_HELP_DAYTONA = "Daytona USA 2: Power Edition, the arcade game. Optional: Battle on the Edge's indoor dome as the beginner course.\nNeeds: dayto2pe.zip\nThe dome: daytona2.zip";
const char* const GAME_HELP_SCUD = "Scud Race Plus, the original arcade game, with enhanced lighting (Settings).\nNeeds: scudplus.zip, scud.zip";
const char* const GAME_HELP_BOTH = "Scud Race's courses in Daytona USA 2's arcade engine: Scud's scenery with Daytona's cars and mirror courses.\nNeeds: dayto2pe.zip, scudplus.zip, scud.zip";

const std::vector<GameRow> display_rows = {
    {"Full sunlight", "Daytona USA 2: roads, lines and walls in the sun as bright as the arcade's. Off: the sun held back, with darker asphalt and richer colours.", GameRow::TOGGLE, FULL_SUN},
    {"Window glare", "Daytona USA 2: the sky shines on the cars' windows. Off: rivals' windows plain, as in the arcade, and a clearer windscreen from the driver's seat.", GameRow::TOGGLE, WINDOW_GLARE},
    {"Car shadow", "Arcade: a flat patch under the other cars, none under yours. Live: every car casts its own shape on the road, from the sun. Live, high: finer edges, more work for the GPU.", GameRow::CHOICE, CAR_SHADOW},
    {"Reflections", "The sky, the road and the walls mirrored in the cars' paint and windows. A little more work for the GPU. Off: the arcade's picture.", GameRow::TOGGLE, REFLECTIONS},
    {"Wet road", "After the rain: the cars, the walls and the sky mirrored in the track. The driving is the same. More work for the GPU. Off: the arcade's dry road.", GameRow::TOGGLE, WET_ROAD},
    {"Headlights", "Scud Race's courses: the cars light their way where it is dark, in tunnels and in the temple. Needs Baked light. Off: the arcade's.", GameRow::TOGGLE, HEADLIGHTS},
    {"Baked light", "On Scud Race's courses the cars and the scenery darken in tunnels, halls and under bridges, and buildings cast shadows, from light worked out when the course is made. Off: the same light everywhere, as in the arcade.", GameRow::TOGGLE, BAKED_LIGHT},
    {"Flame light", "On Scud Race's courses the torches and braziers light the cars and the walls round them, flickering. Off: the arcade's light.", GameRow::TOGGLE, FLAME_LIGHT},
};
const std::vector<GameRow> main_rows = {
    {"Link play", "Race other PCs on your network, a cabinet each: host a race or join one.", GameRow::BUTTON, LINK_PLAY},
};
const std::vector<GameRow> sound_rows = {
    {"Menu music", "A tune from the game's own music board behind the menus (Daytona 2: the first ones are those it never plays).", GameRow::CHOICE, MENU_MUSIC},
    {"Sound test", "Every tune, effect and voice in the game's ROMs, one by one.", GameRow::BUTTON, Rows::SOUND_TEST},
};
const std::vector<GameRow> arcade_rows = {
    {"Race", "", GameRow::SECTION, 0},
    {"Game mode", "Normal: a sprint of the laps below. Grand prix: the three courses in turn. Or an endurance race of 100 to 500 miles.", GameRow::CHOICE, GAME_MODE},
    {"Beginner laps", "Laps of the beginner course in a normal race.", GameRow::CHOICE, LAPS, 0},
    {"Advanced laps", "Laps of the advanced course in a normal race.", GameRow::CHOICE, LAPS, 1},
    {"Expert laps", "Laps of the expert course in a normal race.", GameRow::CHOICE, LAPS, 2},
    {"Difficulty", "How fast the other cars are, and the time you have.", GameRow::CHOICE, DIFFICULTY},
    {"Beginner course", "Outdoor: Power Edition's speedway. The dome: the indoor speedway of the original Battle on the Edge (needs daytona2.zip; made from it the first time, about a minute).", GameRow::CHOICE, BEGINNER},
    {"Cabinet", "", GameRow::SECTION, 0},
    {"Free play", "No coins needed: press start. Off: insert a coin first (5 or Back).", GameRow::TOGGLE, FREE_PLAY},
    {"Region", "The cabinet's country: the language of the game's words and its warning screens. The announcer stays your choice.", GameRow::CHOICE, COUNTRY},
    {"Announcer", "The voice and songs of the race (in any region).", GameRow::CHOICE, VOCAL},
    {"Attract sound", "Sound while the game waits between races.", GameRow::TOGGLE, ATTRACT_SOUND},
    {"Back", "Kept in the board's EEPROM, as on the cabinet; changed here, they apply when the board starts.", GameRow::BUTTON, BACK},
};
const GameRow scud_start_row = {"Scud start", "Scud Race's courses: each starts as in Scud Race (Medium and Expert from a standing grid), or all rolling.", GameRow::CHOICE, SCUD_START};
const char* const SCUD_LAPS_HINT = "Laps in a normal race, also of this course in Daytona USA 2. In Scud Race itself only for region USA or Export: Japan's cabinets keep the game's own.";
const std::vector<GameRow> scud_arcade_rows = {
    {"Race", "", GameRow::SECTION, 0},
    {"Game mode", "Normal: a sprint of the laps below. Grand prix: the courses in turn. Endurance: a long race.", GameRow::CHOICE, GAME_MODE},
    {"Super Beginner laps", SCUD_LAPS_HINT, GameRow::CHOICE, SCUD_LAPS, m3::ScudSettings::SB},
    {"Beginner Day laps", SCUD_LAPS_HINT, GameRow::CHOICE, SCUD_LAPS, m3::ScudSettings::BD},
    {"Beginner Night laps", SCUD_LAPS_HINT, GameRow::CHOICE, SCUD_LAPS, m3::ScudSettings::BN},
    {"Medium laps", SCUD_LAPS_HINT, GameRow::CHOICE, SCUD_LAPS, m3::ScudSettings::MEDIUM},
    {"Expert laps", SCUD_LAPS_HINT, GameRow::CHOICE, SCUD_LAPS, m3::ScudSettings::EXPERT},
    {"Difficulty", "How fast the other cars are, and the time you have.", GameRow::CHOICE, DIFFICULTY},
    {"Cabinet", "", GameRow::SECTION, 0},
    {"Free play", "No coins needed: press start. Off: insert a coin first (5 or Back).", GameRow::TOGGLE, FREE_PLAY},
    {"Region", "The cabinet's country: Japan, or USA (as Sega Super GT) and Export for the game's words in English.", GameRow::CHOICE, SCUD_COUNTRY},
    {"Attract sound", "Sound while the game waits between races.", GameRow::TOGGLE, ATTRACT_SOUND},
    {"Back", "Kept in the board's EEPROM, as on the cabinet; changed here, they apply when the board starts.", GameRow::BUTTON, BACK},
};
} // namespace

void Rows::rows(Slot slot, const std::string& set, const ui::GameList& games, std::vector<GameRow>& out) const {
    switch (slot) {
    case Slot::Display:
        out.clear();
        for (const GameRow& r : display_rows)
            if ((r.id != REFLECTIONS && r.id != WET_ROAD && r.id != HEADLIGHTS && r.id != FULL_SUN && r.id != WINDOW_GLARE) || !scud(set)) out.push_back(r);   // (Scud Race Plus's own cars are not known to the walk; its sun is always full)
        return;
    case Slot::Sound: out = sound_rows; return;
    case Slot::Main: out = main_rows; return;
    case Slot::Arcade:
        if (scud(set)) { out = scud_arcade_rows; return; }
        out.clear();
        for (const GameRow& r : arcade_rows) {
            out.push_back(r);
            // Scud start: Daytona USA 2 + Scud only (the main menu's Game)
            if (r.id == BEGINNER && have(games, "scudplus") && opt.scud_courses) out.push_back(scud_start_row);
        }
        return;
    }
}

int Rows::rows_key(const std::string& set, const ui::GameList& games) const {
    return int(scud(set)) | int(have(games, "scudplus") && opt.scud_courses) << 1;
}

std::string Rows::value_text(const std::string& set, int id, int action) const {
    if (id >= SOUND_TEST) return sound_value(id);
    const m3::D2Settings& g = opt.game;
    switch (id) {
    case BEGINNER: return opt.beginner ? "The dome" : "Outdoor";
    case SCUD_START: return opt.scud_rolling ? "Rolling" : "Default";
    case MENU_MUSIC: {
        if (scud(set)) {   // Scud's music board (TECHNICAL.md 14)
            const int t = opt.scud_menu_music;
            if (!t) return "None";
            const char* name = scud_tune_name(t);
            if (name) return name;
            char u[16];
            snprintf(u, sizeof u, "Tune %d", t);
            return u;
        }
        if (!opt.menu_music) return "None";
        switch (opt.menu_music) {   // the ones the game plays, where (TECHNICAL.md 6)
        case 5: return "Attract";
        case 6: return "Beginner";
        case 7: return "Advanced";
        case 8: return "Expert";
        case 10: return "Selects";
        }
        char t[16];
        snprintf(t, sizeof t, "Tune %d", opt.menu_music);
        return t;
    }
    case GAME_MODE: {
        if (scud(set)) {
            static const char* names[] = {"Normal (sprint)", "Grand prix", "Endurance"};
            return names[std::clamp(opt.scud.game_mode, 0, 2)];
        }
        static const char* names[] = {"Normal (sprint)", "Grand prix", "100 miles", "200 miles", "300 miles", "400 miles", "500 miles"};
        return names[std::clamp(g.game_mode, 0, 6)];
    }
    case LAPS: {
        int n = g.laps[std::clamp(action, 0, 2)];
        return std::to_string(n) + (n == 1 ? " lap" : " laps");
    }
    case SCUD_LAPS: return std::to_string(course_laps(action)) + " laps";
    case DIFFICULTY: {
        static const char* names[] = {"Easy", "Normal", "Hard", "Hardest"};
        return names[std::clamp(scud(set) ? opt.scud.difficulty : g.difficulty, 0, 3)];
    }
    case VOCAL: return g.vocal ? "Mitsuyoshi" : "Dennis";
    case COUNTRY: {
        static const char* names[] = {"International", "Japan", "USA", "Export", "Australia"};
        return names[std::clamp(g.country, 0, 4)];
    }
    case CAR_SHADOW: {
        static const char* names[] = {"Arcade", "Live", "Live, high"};
        return names[std::clamp(opt.car_shadow, 0, 2)];
    }
    case SCUD_COUNTRY: {
        static const char* names[] = {"Japan", "USA", "Export"};
        return names[std::clamp(opt.scud.country, 0, 2)];
    }
    default: return "";
    }
}

bool Rows::toggle(const std::string& set, int id) const {
    switch (id) {
    case REFLECTIONS: return opt.reflections;
    case WET_ROAD: return opt.wet_road;
    case FULL_SUN: return opt.full_sun;
    case WINDOW_GLARE: return opt.window_glare;
    case HEADLIGHTS: return opt.headlights;
    case BAKED_LIGHT: return opt.baked_light;
    case FLAME_LIGHT: return opt.flame_light;
    case FREE_PLAY: return free_play(set);
    case ATTRACT_SOUND: return scud(set) ? opt.scud.advertise : opt.game.advertise;
    default: return false;
    }
}

Request Rows::activate(const std::string& set, int id, int action, int dir, ui::PageMove& move) {
    if (id >= SOUND_TEST) return sound_activate(set, id, dir, move);
    if (id >= LINK_IDS) return link_activate(id, action, move);
    auto step = [&](int& v, int lo, int hi) { v = v + dir > hi ? lo : v + dir < lo ? hi : v + dir; };
    m3::D2Settings& g = opt.game;
    m3::ScudSettings& sc = opt.scud;
    switch (id) {
    case CAR_SHADOW: step(opt.car_shadow, 0, 2); return Request::SettingsChanged;
    case REFLECTIONS: opt.reflections = !opt.reflections; return Request::SettingsChanged;
    case FULL_SUN: opt.full_sun = !opt.full_sun; return Request::SettingsChanged;
    case WINDOW_GLARE: opt.window_glare = !opt.window_glare; return Request::SettingsChanged;
    case WET_ROAD: opt.wet_road = !opt.wet_road; return Request::SettingsChanged;
    case HEADLIGHTS: opt.headlights = !opt.headlights; return Request::SettingsChanged;
    case BAKED_LIGHT: opt.baked_light = !opt.baked_light; return Request::SettingsChanged;
    case FLAME_LIGHT: opt.flame_light = !opt.flame_light; return Request::SettingsChanged;
    case BEGINNER: opt.beginner = !opt.beginner; return Request::SettingsChanged;
    case SCUD_START: opt.scud_rolling = !opt.scud_rolling; return Request::SettingsChanged;
    case MENU_MUSIC: {
        if (scud(set)) {   // Scud's: 0 none, its music 1-9
            opt.scud_menu_music = (std::clamp(opt.scud_menu_music, 0, 9) + dir + 10) % 10;
            return Request::SettingsChanged;
        }
        // the tunes the game never plays first, then the ones it does
        static const int order[] = {0, 1, 2, 3, 4, 12, 13, 14, 18, 5, 6, 7, 8, 10};
        const int n = int(sizeof order / sizeof order[0]);
        int i = 0;
        while (i < n && order[i] != opt.menu_music) i++;
        opt.menu_music = order[((i == n ? 0 : i) + dir + n) % n];
        return Request::SettingsChanged;
    }
    case FREE_PLAY:
        if (scud(set)) {
            if (sc.free_play()) sc.coin_setting = std::clamp(scud_free_play_off, 1, 26);
            else { scud_free_play_off = sc.coin_setting; sc.coin_setting = m3::ScudSettings::FREE_PLAY; }
            opt.scud_known = true;
        } else {
            if (g.free_play()) g.coin_setting = std::clamp(free_play_off, 1, 26);
            else { free_play_off = g.coin_setting; g.coin_setting = m3::D2Settings::FREE_PLAY; }
            opt.game_known = true;
        }
        return Request::ArcadeChanged;
    case ATTRACT_SOUND:
        if (scud(set)) { sc.advertise = !sc.advertise; opt.scud_known = true; }
        else { g.advertise = !g.advertise; opt.game_known = true; }
        return Request::ArcadeChanged;
    case SCUD_COUNTRY:
        sc.country = (std::clamp(sc.country, 0, 2) + dir + 3) % 3;
        opt.scud_known = true;
        return Request::ArcadeChanged;
    case SCUD_LAPS: {
        const int c = std::clamp(action, 0, m3::ScudSettings::COURSES - 1), lo = m3::ScudSettings::LAPS_MIN[c];
        int& v = sc.laps[c];
        v = v + dir > m3::ScudSettings::LAPS_MAX ? lo : v + dir < lo ? m3::ScudSettings::LAPS_MAX : v + dir;
        opt.scud_known = true;
        return Request::ArcadeChanged;
    }
    case GAME_MODE: case LAPS: case DIFFICULTY: case VOCAL: case COUNTRY:
        if (scud(set)) {   // Scud's rows sharing Daytona's ids
            if (id == GAME_MODE) step(sc.game_mode, 0, 2);
            else if (id == DIFFICULTY) step(sc.difficulty, 0, 3);
            opt.scud_known = true;
            return Request::ArcadeChanged;
        }
        switch (id) {
        case GAME_MODE: step(g.game_mode, 0, 6); break;
        case LAPS: {
            static const int lo[3] = {8, 4, 2}, hi[3] = {16, 12, 8};
            const int c = std::clamp(action, 0, 2);
            step(g.laps[c], lo[c], hi[c]);
            break;
        }
        case DIFFICULTY: step(g.difficulty, 0, 3); break;
        case COUNTRY: step(g.country, 0, 4); break;
        default: g.vocal = !g.vocal; break;
        }
        opt.game_known = true;
        return Request::ArcadeChanged;
    default: return Request::None;
    }
}

// Medium: Options' own defaults
static const Rows::Quality QUALITIES[ui::Settings::QUALITY_COUNT] = {
    {0, false, false}, {0, true, true}, {0, true, true}, {1, true, true}, {2, true, true}};

void Rows::set_quality(int level) {
    const Quality& q = QUALITIES[std::clamp(level, 0, ui::Settings::QUALITY_COUNT - 1)];
    opt.car_shadow = q.car_shadow; opt.baked_light = q.baked_light; opt.flame_light = q.flame_light;
}

bool Rows::quality_is(int level) const {
    if (level < 0 || level >= ui::Settings::QUALITY_COUNT) return false;
    const Quality& q = QUALITIES[level];
    return opt.car_shadow == q.car_shadow && opt.baked_light == q.baked_light && opt.flame_light == q.flame_light;
}

bool Rows::free_play(const std::string& set) const {
    return scud(set) ? opt.scud.free_play() : opt.game.free_play();
}

// the games made, then Daytona USA 2 + Scud (Daytona with Scud's courses on
// our select: dayto2pe, scud_courses on; its packs made first: ask)
std::vector<ui::GameChoice> Rows::choices(const ui::GameList& games) const {
    std::vector<ui::GameChoice> v;
    for (const auto& g : games)
        v.push_back({g.first, g.second, scud(g.first) ? GAME_HELP_SCUD : GAME_HELP_DAYTONA, 0, false});
    if (have(games, "scudplus") && have(games, "dayto2pe")) v.push_back({"dayto2pe", GAME_BOTH, GAME_HELP_BOTH, 1, scud_needs_prep});
    return v;
}

int Rows::chosen(const std::string& set, const ui::GameList& games) const {
    const bool both = have(games, "scudplus") && have(games, "dayto2pe");
    if (both && set == "dayto2pe" && opt.scud_courses) return int(games.size());
    for (int i = 0; i < int(games.size()); i++) if (games[size_t(i)].first == set) return i;
    return 0;
}

void Rows::choose(const ui::GameChoice& c) { opt.scud_courses = c.tag == 1; }

// the Courses pop-up (Daytona USA 2 + Scud chosen, Scud Race's courses not
// made yet): OK makes them now (and Daytona's board, if Scud's was running)
ui::AskText Rows::ask_text(const ui::GameChoice& c) const {
    (void)c;
    return {"Scud Race's courses", {
        "Their scenery is made once from your Scud Race zips, on this",
        "computer: about " + std::to_string(scud_prep_minutes) + " minutes, ~150 MB kept in cache/.",
        "OK makes them now (you may go on while they finish).",
    }};
}

Request Rows::ask_accept(const ui::GameChoice& c) {
    choose(c);
    asks.ask = Ask::ScudAccept;
    return Request::Game;
}

int Rows::course_laps(int course) const { return opt.scud.laps[std::clamp(course, 0, m3::ScudSettings::COURSES - 1)]; }

ui::GameNames Rows::names(const std::string& set) const {
    if (scud(set)) return {"SCUD RACE", "PLUS", "1996,1997"};
    return {"DAYTONA USA 2", "POWER EDITION", "1994,1998"};
}

} // namespace cab
