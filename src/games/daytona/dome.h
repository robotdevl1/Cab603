// The dome (stage 9, TECHNICAL.md 12): Battle on the Edge's BEGINNER
// scenery (the indoor speedway) drawn in Power Edition's BEGINNER race.
// The same pack carries a Scud Race Plus course's scenery round a Scud
// course grafted into Daytona 2 (stage 11 B, TECHNICAL.md 15).
// Both games have the track in the same world coordinates, and BotE's
// course is static data once loaded: its culling RAM (section nodes placed
// by their own translations), VROM models and texture sheets. Only the
// choice of sections follows the camera, so the pack holds, for camera
// positions along the track, the sections BotE itself drew there.
// The pack is made on the player's machine from their daytona2 ROMs, by
// running BotE on our board to its BEGINNER race (make_dome_pack); never
// shared.
#pragma once
#include <memory>
#include "core/platform/rom_file.h"
#include "core/board/real3d.h"
#include "core/video/scene_extras.h"
#include "../scud/scud_bowling.h"
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace m3 {

// culling RAM words of each game's BEGINNER scenery (fixed: loaded from ROM)
enum : uint32_t {
    PE_COURSE_LO = 0x90000, PE_COURSE_HI = 0x96000,    // PE: road, sky, stands
    PE_FENCES_LO = 0x60000, PE_FENCES_HI = 0x80000,    // PE: fences (under its own viewport)
    // in that range, what the attract leaves to a pack (issue #15): the fences themselves, the
    // aircraft over the course and the pit's barriers. The rest is the attract's own: the starter's flag,
    // the car in the pit lane, the burning car, AM2's logo (TECHNICAL 12 "The attract in the dome")
    PE_FENCES_ONLY_LO = 0x66000, PE_FENCES_ONLY_HI = 0x6a000,
    PE_AIRCRAFT_LO = 0x799ca, PE_AIRCRAFT_HI = 0x79b64, PE_BARRIER = 0x79f3c,
    PE_SKY_LO = 0x9567c, PE_SKY_HI = 0x957a8,          // most of PE's sky (the attract keeps it behind the dome's)
    // and what CHALLENGE (course 0) has there of its own (issue #16): the tunnel from EXPERT's
    // part into the oval and its HUD map (TECHNICAL 12 "CHALLENGE in the dome")
    PE_TUNNEL_LO = 0x7a324, PE_TUNNEL_HI = 0x7a37e, PE_CHALLENGE_MAP_LO = 0x7a9c8, PE_CHALLENGE_MAP_HI = 0x7ab00,
    BOTE_COURSE_LO = 0xb7d5e, BOTE_COURSE_HI = 0xd09a8, // BotE: the two blocks loaded with the course
    // Scud Race Plus: the course's block (loaded with the course at 0x8C140000)
    // and, loaded at boot, its far backdrop and its sea (TECHNICAL 15)
    SCUD_COURSE_LO = 0x50000, SCUD_COURSE_HI = 0x100000,
    SCUD_BACKDROP_LO = 0x41620, SCUD_BACKDROP_HI = 0x41820,
    SCUD_SEA_LO = 0x4c100, SCUD_SEA_HI = 0x4c6d0,
    // inside the sea's range: the four wheels Scud's pit crew puts on (nodes
    // 0x4C3EA-0x4C408 on every pit course; TECHNICAL 15 "Scud's pit crew in the packs")
    SCUD_PIT_WHEELS_LO = 0x4c3ea, SCUD_PIT_WHEELS_HI = 0x4c412,
    // loaded at boot: MEDIUM's stone head in the START hall (its LOD table under
    // it), kept out of the baked light (TECHNICAL 5d "The head left out of the baked light")
    SCUD_MEDIUM_HEAD = 0x36af6,
    // the HUD map: PE's BEGINNER map node (node number 0x4B5, three VROM
    // models in world coordinates; TECHNICAL 15)
    PE_MAP_NODE = 0x557fe
};
// Scud Race Plus's HUD map node for a course (loaded at boot: in every pack's
// culling RAM), found on our board in each course's race (TECHNICAL 15)
inline uint32_t scud_map_node(int course) {
    static const uint32_t nodes[5] = {0x413a4, 0x4152a, 0x41318, 0x41458, 0x483c6};
    return course >= 0 && course < 5 ? nodes[course] : 0;
}

struct RaceExtras;

// a pack answers the scene walk's extras (scene_extras.h; through
// RaceExtras, race_extras.h) for the frames it is drawn in: PE's BEGINNER
// sections (and then its fences, not in the cars' viewport) replaced by the
// pack's, PE's HUD map swapped for a Scud course's
struct DomePack {
    using At = SceneExtras::At;
    using NodeAsk = SceneExtras::NodeAsk;
    using Item = SceneExtras::Item;
    using Substitute = SceneExtras::Substitute;
    At at_node(NodeAsk&, bool cars_viewport, bool attract = false, bool challenge = false) const;
    void substitute(const RaceExtras&, const float cam[3], const float view[4][4], bool baked_light, Substitute& out) const;
    int64_t recorded_at(uint32_t node, const float at[3]) const;   // the recorded object of that node standing there (an index of `sections`), or -1
    Real3D mem;                        // BotE's culling RAM, polygon RAM, sheets; vrom points at `vrom`
    std::shared_ptr<plat::RomFile> vrom;   // the set's vrom.bin, mapped (read only; copies of the pack share it)
    std::vector<uint32_t> sections;    // section instances: the node (culling RAM word)
    std::vector<float> mats;           // and its matrix relative to the camera (12 floats each)
    std::vector<float> cams;           // camera positions, 3 floats a sample
    std::vector<uint64_t> bits;        // per sample, `words` words: which sections BotE drew there
    uint32_t words = 0;
    uint32_t map_node = 0;             // a Scud course's HUD map node in `mem`, drawn in place of PE's (set by the loader, not saved)
    // the recorded game's lighting where each sample was taken (LIGHT floats a
    // sample: sun in world space, intensity, ambient, fog colour, density,
    // start, ambient; TECHNICAL 15); drawn in place of PE's when own_light
    enum { LIGHT = 11 };
    std::vector<float> lights;
    bool own_light = false;            // set by the loader (Scud's packs), not saved
    // light along the track (lighting Step 2a, TECHNICAL 5d "Light along the
    // track"; light_bake.h): per sample LANES probes across the road (the
    // middle one at the recorded run's place), each near the road (x, y, z)
    // with the share of the sun and of the sky it sees (-1: not used);
    // empty: none (BotE's dome)
    enum { PROBE = 5, LANES = 5 };
    std::vector<float> probes;
    // the light at a world place (a car's): sun and sky seen, from the probes
    // near it (two nearest blended); false when none is near (then 1, 1)
    bool probe_at(const float p[3], float& sun, float& sky) const;
    std::unordered_map<uint64_t, std::vector<uint32_t>> probe_grid;   // worked out on load: 16-unit cells (x, z) -> samples
    void find_probe_grid();
    // flame light (proof of concept, TECHNICAL 5d "Flame light"): the places of
    // the pack's flames (Scud MEDIUM's torches and braziers: camera-facing
    // billboards stepping through a run of nodes a frame), 3 floats each, world
    // space; worked out on load (light_bake.h pack_flames)
    std::vector<float> flames;
    // baked light on the scenery (lighting 2b, TECHNICAL 5d): per polygon of
    // each instance (as loaded: the course's, then the objects) 4 slots of
    // (sun, sky) seen bytes; vlight_first: instances + 1 offsets (polygons);
    // moving instances none. Empty: none
    std::vector<uint8_t> vlight;
    std::vector<uint32_t> vlight_first;
    mutable int64_t nearest = -1;      // choose(): the nearest sample
    const float* light_here() const { return own_light && nearest >= 0 && lights.size() == samples() * LIGHT ? &lights[size_t(nearest) * LIGHT] : nullptr; }
    // moving things (birds, a spinning wheel): instances of a node BotE drew
    // with many matrices, each for a few frames. Not chosen by place (they
    // would stand where recorded) but played back in time: a playhead steps
    // one recorded frame per frame while its camera stays near ours.
    std::vector<uint8_t> moving;       // per instance (worked out on load)
    // objects (Scud's yachts, palms, planes, pins: models placed outside the
    // course's ranges; TECHNICAL 15): instances as the sections' (node, matrix
    // relative to the camera), listed per sample (obj_first: samples + 1
    // offsets into obj_ids). On load they join `sections` / `mats` after the
    // course's own (`course_sections` of them): still ones chosen by place,
    // moving ones (seen in few samples) by the playhead.
    std::vector<uint32_t> obj_nodes, obj_first, obj_ids;
    std::vector<float> obj_mats;
    std::vector<uint8_t> obj_moving;   // per object, worked out by make_scenery_pack
    size_t course_sections = 0;
    // a piece of the game's tile-layer art for our own HUD (SUPER BEGINNER's
    // pin map, TECHNICAL 15): width, height, then width x height RGBA (0 =
    // transparent), then one 8x8 tile (the pin); empty when the source has none
    std::vector<uint32_t> hud_art;
    // Scud's row of the tank's hit counters (TECHNICAL 15 "The tank's hit
    // counters"; plan step 5g), from the tank's own run: HIT_W x HIT_H RGBA
    // (its three icons and "10 X", "5 X", "1 X"; the counters' cells empty),
    // then the ten digits, HIT_DW x HIT_DH each; empty when not recorded
    static constexpr int HIT_COL = 17, HIT_ROW = 43, HIT_W = 28 * 8, HIT_H = 4 * 8, HIT_DW = 16, HIT_DH = 24;
    std::vector<uint32_t> hit_art;
    // the game's sky as a tile layer (SUPER BEGINNER, TECHNICAL 15 "SB's sky
    // through the windows"): the layer's whole 512-pixel width, 384 lines as
    // the game shows them (RGBA, 0 = transparent), drawn below the 3D in
    // place of Daytona's layers, scrolled by the camera's heading
    // (Scene::sky_x); empty when the source has none
    std::vector<uint32_t> sky_art;
    // things that run on the game's own clock wherever the camera is (SUPER
    // BEGINNER's cat chasing its rat round the room, TECHNICAL 15): per
    // recorded frame (track_first: frames + 1 offsets) their nodes and world
    // matrices; replayed in a loop by time (track_at), not by place, and
    // left out of the objects above
    std::vector<uint32_t> track_first, track_nodes;
    std::vector<float> track_mats;
    uint32_t track_loop[2] = {0, 0};   // the frames looped over (from, to): where the ends meet (worked out on load)
    void find_track_loop();
    // the track's objects at time t (frames; any count, looped) added to out
    void track_at(uint64_t t, std::vector<bowling::Object>& out) const;
    // the recorded game's cars as they looked (SUPER BEGINNER's toys, TECHNICAL
    // 15): per kind of car (toy_first: 256 + 1 offsets) its parts' nodes and
    // their matrices relative to the car's (12 floats each), and each car's
    // kind (toy_kinds, by car number); empty: none
    std::vector<uint32_t> toy_first, toy_nodes;
    std::vector<float> toy_mats;
    std::vector<uint8_t> toy_kinds;
    // per kind (256, or empty): n > 0 its n parts are poses drawn one at a time
    // in turn (SB's cat special running), else all at once
    std::vector<uint8_t> toy_cycle;
    // per kind (256 x 3, or empty): where the recorded game's chase camera sat
    // in the toy's axes (SB's specials: our near chase view is moved there)
    std::vector<float> toy_cam;
    // SB's specials' START actions (TECHNICAL 15 "The rocket's flame and the
    // tank's shell recorded"; plan step 5c): kind TOY_FLAME the rocket's flame
    // (8 frames, toy_cycle, in the rocket's axes: drawn with kind 3 while it
    // boosts, one a picture), kind TOY_SHELL the tank's shell (one part, turned
    // as the tank's axes, no place: drawn by shells_at)
    static constexpr int TOY_ROCKET = 3, TOY_FLAME = 0xF0, TOY_SHELL = 0xF1;   // (4 is Scud's own kind for the player's plain car)
    // each shell (place and velocity in the world, 6 floats) as an object at
    // its place, turned along its velocity, added to out; nothing without one
    void shells_at(const std::vector<float>& shells, std::vector<bowling::Object>& out) const;
    mutable int64_t play = -1;         // the playhead (sample); one caller a frame (the game thread)
    // Scud's LED lap board (BEGINNER NIGHT's, over the line; bug 24, TECHNICAL
    // 15 "The lap board follows Daytona's laps"): Scud draws models of a table
    // of 32 (culling nodes from BOARD_NODE, 10 words apart; entry 16 the board
    // dark, 17 START, 18 LAPS TO GO, 19 FINAL LAP, 20 GOAL, 21-30 the digits
    // 0-9, 31 a blank digit), lit 8 frames and dark 8. The recording holds only
    // the messages of its own laps, so the recorded pieces are swapped for the
    // ones Daytona's laps call for: instances of entries 16-20 at the board's
    // place and of the digits at the tens' and the ones' places, added on load
    static constexpr uint32_t BOARD_NODE = 0x37A06, BOARD_STEP = 10;
    uint32_t board_first = 0;          // the first instance added (0: no board); recorded ones are below
    uint32_t board_msg[5] = {}, board_tens[11] = {}, board_ones[11] = {};   // added instances (entries 16-20; digits 0-9 and blank; 0 none)
    void find_board();
    // the board's recorded pieces in `out` replaced by Scud's message for
    // `done` laps of `total` (Scud's count: one more past half the lap;
    // done < 0: left as recorded), lit by `frame`
    void board_now(std::vector<uint32_t>& out, int done, int total, uint64_t frame) const;

    size_t samples() const { return cams.size() / 3; }
    // the sections to draw from a camera position (instance numbers): the still
    // ones of the nearest samples, the moving ones of the playhead's sample
    void choose(const float cam[3], std::vector<uint32_t>& out) const;
    void find_moving();
    // the recording's short holes in its course sections' flipbooks filled at
    // load (the dome's waterfall going out as we drive past: dome.cpp
    // flipbook_holes). Set by the dome's loads only: some of Scud's flipbooks
    // blink every other frame in the arcade; its rings are clock_rings'
    bool fill_flipbook_holes = false;
    // choose(): still sections from every sample this much further than the nearest, beside
    // the 12 nearest (0: those alone); the dome and Scud's packs alike
    static constexpr float REACH = 200.0f;
    float reach = REACH;
    // flipbooks that are whole rings (the dome's waterfalls, 5 of 16 frames): instances in
    // the order drawn; moving[] is 2 for them (find_moving, with fill_flipbook_holes)
    // Scud's packs: by the recording's clock (clock_rings), objects among them
    std::vector<std::vector<uint32_t>> rings;
    std::vector<uint32_t> ring_of;   // per instance with moving[] 2: its ring (Scud's packs)
    mutable uint64_t ring_clock = 0;
    bool save(const std::string& path) const;
    bool load(const std::string& path, const std::string& vrom_path, std::string& err);
    static bool current(const std::string& path);   // a pack of this version is there
};

// Where a pack's scenery comes from (TECHNICAL.md 12, 15): a game run on our
// board from a new EEPROM (LINK ID SINGLE poked) to a race, its presses, and
// the culling RAM ranges of the sections recorded (each frame from
// record_from; the memories kept at snapshot_at).
struct ScenerySource {
    std::string what;                  // for messages
    int step = 0x21;                   // the board's step (node formats)
    std::vector<std::pair<uint32_t, uint32_t>> ranges;
    struct Hold { uint32_t from, until; uint8_t in0_low = 0; int analog = -1; uint8_t value = 0; };
    std::vector<Hold> presses;         // in0 bits held low, or an analog channel set
    uint32_t record_from = 0, snapshot_at = 0, last = 0;
    // a RAM word (32 bits) raised to at least floor every frame from record_from: Scud's race timer, so the run
    // never times out before it has come round the course again on the racing line
    uint32_t floor_addr = 0, floor_value = 0;
    // steering from steer_from (0: none): the wheel turned toward a point of
    // the car's AI line ahead, so the recorded run goes round the whole course
    // (Scud: without it the car hits the walls and stops part way; TECHNICAL 15)
    struct Steer { uint32_t from = 0, car = 0, line = 0, point = 0, lines = 0; int nlines = 4;   // car block; its offsets of the line pointer and of the word whose low half is the point's byte offset; RAM word with e1
                   // a detour (the pit lane): from frame via_from, within 40 units of its first point, the car aims at
                   // the nearest point left (then the next, within 10 or passed), so it goes on from where the game put it
                   std::vector<std::pair<float, float>> via; uint32_t via_from = 0; };
    Steer steer;
    size_t min_frames = 1000, min_sections = 500;   // below these the run went wrong
    // objects outside the ranges recorded too, but for those within car_near
    // of a car (ncars blocks of car_stride bytes from cars, x / y / z floats
    // at +0x1C / +0x20 / +0x24): the cars themselves, their sparks and smoke
    bool objects = false;
    uint32_t cars = 0, car_stride = 0x300;
    int ncars = 0;
    float car_near = 8.0f;
    // and within car_near of the player's pit box (x, z; Scud's crew and its
    // wheels stand there from the pit's start, before the car comes)
    bool has_box = false;
    float box[2] = {0, 0};
    // tile-layer art kept in the pack (hud_art): when the block of `cols` x
    // `rows` tiles at (col, row) of layer `layer` starts with tile `first`,
    // that block drawn with tiles first, first + 1 ... (row by row; whatever
    // sits on it then, e.g. pins) and the tile `pin` alone
    struct TileArt { int layer = -1, col = 0, row = 0, cols = 0, rows = 0; uint16_t first = 0, pin = 0; };
    TileArt art;
    int sky_layer = -1;                // a tile layer kept whole at snapshot_at (DomePack::sky_art)
    // the cars' own parts recorded (DomePack::toy_*; SUPER BEGINNER's toys,
    // drawn in place of Daytona's AI cars): per car block, the parts within
    // toy_r of it where the camera came nearest to it;
    // 5: SB's bus is placed by its front axle, its rear wheels ~4.4 behind
    bool toys = false;
    float toy_r = 5.0f;
    uint32_t toy_kind = 0;             // the car block's byte holding the car's kind
    // SUPER BEGINNER's special cars (the car block's +5 = 0 bus, 1 cat, 2 tank, 3
    // rocket, with START held at the car pick) recorded as toy kinds 0-3, each
    // from a short run of its own (TECHNICAL 15)
    bool specials = false;
    bool probes = false;               // light along the track baked into the pack (Scud's courses)
    // nodes (ranges, from <= node < to) recorded as a track (DomePack::track_*), not as objects
    std::vector<std::pair<uint32_t, uint32_t>> track;
};
// the pack's sky layer (sky_art) at x scroll sky_x into the layers below the
// 3D (width x 384, the arcade's 496 centred), in place of what is there;
// false (nothing done) when the pack has none or sky_x < 0. Only in the rows of
// the scene's main viewport: the staff roll's is a window (rows 52-329), its
// bars and logos in that same layer
bool draw_sky(const DomePack& pack, int sky_x, const Scene& scene, uint32_t* below, int width);

ScenerySource bote_dome_source();      // BotE's BEGINNER: the dome
ScenerySource scud_course_source(int course);   // Scud Race Plus, its course index (0 BEGINNER DAY .. 4 SUPER BEGINNER)

// the source's game (data dir `data`) run to its race and round it; the pack
// written to `out`. progress(0..1) now and then. ~8000 frames of emulation.
// debug (TECHNICAL 15, the missing objects): called after each frame of a
// pack's run when set (cab603_headless M3_PACK_DUMP=N: the 3D memories every N frames)
class Model3;
extern std::function<void(Model3&, uint64_t)> scenery_debug_frame;
bool make_scenery_pack(const std::string& data, const ScenerySource& src, const std::string& out, std::string& err,
                       const std::function<void(float)>& progress = {});
inline bool make_dome_pack(const std::string& bote, const std::string& out, std::string& err,
                           const std::function<void(float)>& progress = {}) {
    return make_scenery_pack(bote, bote_dome_source(), out, err, progress);
}

// The other scenery for one game (TECHNICAL.md 12, "VIEW on the course
// select"): VIEW held on PE's course select as BEGINNER is chosen races it
// in the scenery that is not the default; the select's red corners around
// BEGINNER turn blue while VIEW is held there. Read once a frame from PE's
// work RAM (big-endian bytes) and the board's in2 (VIEW buttons 0x0f,
// active low).
enum : uint32_t {
    PE_MODE = 0x105005,       // game mode: < 0x0c attract, 0x0d the selects, 0x0e-0x11 race, 0x16-0x19 after it
    PE_SUBMODE = 0x105006,    // in mode 0x0d: 0x0a course select, 0x0b chosen, 0x0c car select
    PE_RACE_COURSE = 0x105fc4, // the course raced, the same numbers (0x105fc5 changes along CHALLENGE: 2 in its first part)
    PE_COURSE = 0x105fc5,     // the course under the cursor: 1 BEGINNER, 2 MEDIUM, 3 EXPERT, 0 MIX
    PE_SELECT_CORNERS = 0x72e40b,  // VROM model: the red corners around the chosen course (untextured)
    PE_CAR_CORNERS = 0x72e359      // VROM model: the car select's red frame round the chosen card (AT/MT's is 0x72e2a7)
};
struct DomeChoice {
    bool flip = false;   // this game's BEGINNER in the other scenery
    bool blue = false;   // the corners drawn blue (VIEW held on BEGINNER at the select)
    void frame(const uint8_t* ram, uint8_t in2) {
        const uint8_t mode = ram[PE_MODE];
        const bool selecting = mode == 0x0d && ram[PE_SUBMODE] == 0x0a;
        const bool held = selecting && (in2 & 0x0f) != 0x0f && ram[PE_COURSE] == 1;
        if (mode < 0x0c) flip = false;    // attract: the default again
        if (selecting) flip = held;       // the last frame of the select decides
        blue = held;
    }
    bool dome(bool default_dome) const { return default_dome != flip; }
};

// the rings of poses that keep to the recording's clock (dome.cpp; Scud's water, flags, signs):
// at: each instance's samples, in order; place: its translation (3 floats)
std::vector<std::vector<uint32_t>> clock_rings(const std::vector<std::vector<uint32_t>>& at, const std::function<const float*(uint32_t)>& place);

// where the pack lives (made from the player's daytona2 ROMs)
inline std::string dome_pack_path() { return "cache/daytona2/dome.bin"; }
// a Scud course's scenery (stage 11 B; made from the player's scudplus ROMs)
inline std::string scud_scenery_path(int course) { return "cache/scudplus/scenery" + std::to_string(course) + ".bin"; }

} // namespace m3
