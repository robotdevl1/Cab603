// A Scud Race Plus course in Daytona USA 2's program (stage 11 B,
// TECHNICAL.md 15): Scud's course tables put in Daytona 2 PE's program ROM
// and its directory entry 1 (BEGINNER) pointed at them. Made on the player's
// machine from their own ROMs, in memory; never written to disk but by the
// developer's --scud-graft. The same work as tools/dev/scud_course.py graft
// (byte for byte: the tool is the reference).
#pragma once
#include "scud_signs.h"
#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace m3 {
class Model3;
namespace scud_graft {

// Daytona's select screens' music: the DSB2 stream starting here (its 0A),
// played silent under Scud's selects tune (Dsb2::swap_select)
constexpr uint32_t SELECT_STREAM = 0xB1427A;

// what the graft changes in PE's program ROM (offsets in the 8 MB fixed
// window, 0xFF800000) and in the program's RAM copy (the pit-entry zones)
struct Graft {
    std::vector<std::pair<uint32_t, std::vector<uint8_t>>> rom;   // (offset, bytes)
    // program RAM written when applied (boot copies of ROM 0xFFE00000 + address, also in `rom`): the
    // pit's per-course pointers for BEGINNER (entry zone, path, boxes) and its boxes' side (TECHNICAL 15)
    std::vector<std::pair<uint32_t, std::vector<uint8_t>>> ram;   // (address, bytes)
    bool pit = false;   // Daytona's pit on Scud's lane (false: none, BEGINNER's entry zone a dummy)
    uint32_t exits[8] = {};   // the exit path from each box (program addresses; box 0's in the tables)
    // the lane's middle (x, z) from its mouth to the road, and its own ground (a byte per road polygon):
    // Hook::finish_in_lane keeps a car that finishes in the lane on it (TECHNICAL 15 "pit lane on the final lap")
    std::vector<std::pair<float, float>> lane;
    std::vector<uint8_t> lane_ground;
    // the walls near the lane (kinds 5 and 6; four (x, z) corners and the height each): after the finish
    // a car is not steered across one (finish_in_lane; TECHNICAL 15 "After the finish beside BEGINNER NIGHT's pit")
    std::vector<std::array<float, 9>> lane_walls;
    int course = -1;
    // the HUD map's record for BEGINNER (program RAM 0xCF968, TECHNICAL 15):
    // scale, centre x, y, z (big-endian floats) fitted to Scud's road
    uint8_t map[16] = {};
    // where Scud's road passes over itself (MEDIUM's bridge): Daytona's road
    // walk is flat (x, z) and takes the first quad it finds in the cell's
    // list (TECHNICAL 15), so each such cell's list is kept in two orders and
    // levels() writes the one whose first quads are at the height of the car
    // nearest the cell
    struct Level {
        uint32_t off = 0;                // the cell's list in the ROM window (count, cell, entries)
        float x = 0, z = 0, mid = 0;     // the cell's centre; the height between its two levels
        std::vector<uint8_t> low, high;  // the list, lower quads first / upper first
    };
    std::vector<Level> levels;
    // the time (TECHNICAL 15 "Checkpoints and time"): BEGINNER's record's
    // pointers to Scud's start times and checkpoints (program RAM 0xDA1A4),
    // and what a checkpoint adds in Scud by difficulty (frames)
    uint8_t rec[8] = {};
    uint32_t ext[4] = {};
    signs::Layout signs;   // Scud's loose signs by the road (nothing of the program's: scud_signs.h moves them)
};
struct Options {
    bool pit = false;        // test: keep BEGINNER's pit (no Scud pit, the zone not made a dummy)
    bool sections = false;   // test: keep Scud's section numbers
};
// Scud's course (0 BEGINNER DAY, 1 MEDIUM, 2 BEGINNER NIGHT, 3 EXPERT, 4 SUPER
// BEGINNER) for PE's ROM `pe` (crom.bin, 8 MB) from Scud's `scud` (its crom.bin)
bool make(const std::vector<uint8_t>& pe, const std::vector<uint8_t>& scud, int course, Graft& out, std::string& err,
          Options opt = {});
// the graft written into a ROM image (the developer's check against the tool)
void write(const Graft& g, std::vector<uint8_t>& crom);

// in a running board: the course tables are copied from the directory at each
// race start, so applied before it the race is on Scud's course; undo puts
// Daytona's bytes back (ROM, the pit-zone pointer and the map record in
// program RAM)
struct Applied {
    std::vector<std::pair<uint32_t, std::vector<uint8_t>>> rom;   // the bytes replaced
    std::vector<std::pair<uint32_t, std::vector<uint8_t>>> ram;   // program RAM replaced
    uint8_t map[16] = {};
    uint8_t rec[8] = {};
    std::vector<int8_t> level;   // per Graft::levels, the order written (-1 none yet, 0 low, 1 high)
    std::vector<std::pair<uint32_t, std::vector<uint8_t>>> rules;   // program RAM the race rules replaced (Hook::frame)
    std::vector<std::pair<uint32_t, std::vector<uint8_t>>> staff;   // the staff roll's camera keys changed for the race's road
    bool on = false;
};
void apply(Model3& b, const Graft& g, Applied& a);
void undo(Model3& b, Applied& a);
// each frame while applied: the cells over which the road passes itself get
// the list order for the car nearest each (the player's first, within 48 units)
void levels(Model3& b, const Graft& g, Applied& a);

// when to put the graft in and take it out, read from PE's work RAM each
// frame (TECHNICAL 12, 15): at the course select (mode 0x0d, submode 0x0a:
// before the race start's course load) the chosen course goes in; back in the
// attract (mode below 0x0c) Daytona's BEGINNER comes back
//
// With `ask` (our course select in place of Daytona's): at Daytona's select
// `asking` is raised and nothing is grafted until choose(n); then the graft
// goes in and Daytona's own select is passed on BEGINNER by inputs() (the
// wheel centred, the gas pulsed) until the game leaves it. Without `ask` the
// choice is dropped: the next select is Daytona's own (a race on a grafted
// course keeps it until the attract).
struct Hook {
    int want = -1;          // the course chosen for the next race (-1: Daytona's own)
    Graft graft;            // made for `want` (made again when it changes)
    Applied applied;
    bool at_select = false; // PE's course select is up (this frame)
    bool ask = false;       // our select chooses: wait for choose() at each of Daytona's selects
    bool asking = false;    // Daytona's select is up, no course chosen for it yet
    bool passing = false;   // chosen: inputs() passes Daytona's select
    int pass_frames = 0;
    // the race rules on a Scud course (TECHNICAL 15 "Laps and the start"):
    // its laps in a normal race (by course: BD, MEDIUM, BN, EXPERT, SB; Scud's
    // own by default, the player's Scud laps settings in the window), and
    // whether every course starts rolling (else MEDIUM and EXPERT stand, as in Scud)
    int laps[5] = {4, 3, 4, 3, 6};
    bool rolling = false;
    // the AI cars' damage kept (TECHNICAL 15 "AI cars smoking on EXPERT"): each car's last
    // damage seen and its remainder, in hundredths
    uint16_t ai_damage[40] = {};
    uint16_t ai_damage_rest[40] = {};
    // the staff roll, the results and the name entry (PE's modes from 0x15)
    static bool staff_roll(const Model3& b);
    bool staff_taping = false;   // the race is on and recorded for the staff roll
    int staff_shot = 0;     // the staff roll's recorder: its shot last frame (TECHNICAL 15 "The win animation on a Scud course")
    // the special's START actions in an SB race (Scud's, TECHNICAL 15 "The
    // specials' START actions"; plan step 5): the rocket's three boosts of 171
    // frames, the tank's shell, the bus's horn and the cat's meow. Run by
    // frame() from START (in0 bit 0x10 low) as the board saw it this frame
    struct Shell {
        bool live = false;
        float p[3] = {}, v[3] = {};   // place and velocity, Daytona's world (units, units a frame)
        int age = 0;
    };
    struct Specials {
        bool held = false;        // START last frame
        int boosts = 3;           // the rocket's boosts left this race
        int boost = 0;            // frames of boost left
        int reload = 0;           // the tank's frames until the next shell
        int repeat = 0;           // the horn / meow: frames until it sounds again while held
        Shell shell;
        int hit_car = -1, hit_wait = 0;   // a car hit, its speed cut after the flip has started
        uint8_t hits[3] = {};     // the tank's hits on Scud's rocket cars, tanks, buses (its row's order; plan step 5g; 0-99)
    } sp;
    // sound commands for Scud's sound board (A0 XX XX as 0xA0XXXX), taken by the caller
    std::vector<uint32_t> sounds;
    bool boosting() const { return sp.boost > 0; }
    // SB's toy kind of each of Daytona's cars, as drawn (DomePack::toy_kinds,
    // by car number modulo its size; set by the caller from the pack): a hit
    // counted by it, as Scud counts by kind (0x0a rocket car, 8 tank, 9 bus)
    std::vector<uint8_t> toy_kinds;
    void specials(Model3& b);
    // after the board's frame; make(): the graft for a course (its ROMs read by the caller)
    void frame(Model3& b, const std::function<bool(int, Graft&)>& make);
    // mirrored: the race on it mirrored (Scud's "reverse": START held at the
    // pick; TECHNICAL 15 "Scud's 'reverse' is a mirror"), until the next choice
    void choose(int course, bool mirrored = false) { want = course; mirror = mirrored; special = -1; asking = false; passing = hiding = true; pass_frames = 0; }
    bool mirror = false;
    // racing a Scud course mirrored now (PE's race modes 0x0e-0x11): the
    // picture flipped (Scene::mirror) and the steering turned round (inputs())
    bool mirrored(const Model3& b) const;
    // SUPER BEGINNER's special car (Scud's, TECHNICAL 15 "SB's special cars in
    // the graft"): START held when Daytona's car select is left (the last
    // frame of step 0x0c decides) gives the player's car the toy of the card
    // under the cursor by position: EASY the bus, NORMAL the tank, HARD the
    // cat, SPECIAL the rocket car (Scud's cards' order). A toy kind (the
    // pack's 0 bus, 1 cat, 2 tank, 3 rocket); -1 none. Kept to the attract
    int special = -1;
    // Daytona's car select up with START held on SB grafted: a special is asked
    // for (its frame drawn blue, Scene::car_corners_blue)
    bool special_asked(const Model3& b) const;
    // the player's car drawn as that toy now (SB grafted, PE's race modes); -1 not
    int special_now(const Model3& b) const;
    // the same, and after the race too (0x12-0x19: past the line, the
    // results; bug 16): the special is still the player's car there
    int special_drawn(const Model3& b) const;
    // the race on screen: PE's mode 0x0f from submode 6 (the "Gentlemen, start
    // your engines" screen is 0x0f 0-5) to 0x11; the tank's hit counters wait
    // for it (bug 25)
    static bool race_shown(const Model3& b);
    // Scud's LED lap board (bug 24): the player's laps done, plus one past
    // half the lap, as Scud counts for its board (the rolling start's 0xFFFF
    // as 0), and the race's laps; done -1 when not grafted or not in a race
    void lap_board(const Model3& b, int& done, int& laps) const;
    // (its state: the first half of a lap met since the race began, so the
    // grid behind the line reads START; the laps done and when they changed,
    // so the frame the line is crossed, the AI point not yet past it, does not
    // count one ahead)
    mutable bool board_half_met = false;
    mutable uint16_t board_laps_was = 0xffff;
    mutable uint64_t board_laps_at = 0;
    // before the board's frame: the cabinet's inputs while Daytona's select is
    // passed, and neutral ones (the wheel centred, no gas, START up) while
    // our select is over it (asking), so Daytona's never moves or decides
    void inputs(Model3& b);
    // PE's select timer (0x105008, frames; 570 at the select's start, 0:
    // Daytona decides; TECHNICAL 15 "PE's course select: nodes, timer, ...")
    static uint32_t select_timer(const Model3& b);
    // Daytona's screens after our choice, until its car select is up: its
    // select passed (step 0x0a), "course decided" (0x0b) and step 0x0c's
    // 90-frame wait (TECHNICAL 15); the window keeps them under black and
    // runs the board at full speed
    bool hiding = false;
    bool lane_finish = false;   // the player's car finished in the pit lane and is kept on it (finish_in_lane)
    bool wall_hold = false;     // after the finish, the player's car held off a wall by the lane (finish_in_lane)
    bool unseen() const { return hiding; }
    int racing() const { return applied.on ? graft.course : -1; }   // the Scud course in BEGINNER's slot now
    bool signs() const { return applied.on && !graft.signs.places.empty(); }   // with loose signs by its road (scud_signs.h)
};

}  // namespace scud_graft
}  // namespace m3
