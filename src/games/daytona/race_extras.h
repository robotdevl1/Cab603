// Daytona's additions to the core's scene walk (scene_extras.h; core split
// phase 1 step 3b, TECHNICAL 18): the dome or a Scud pack in place of PE's
// course (DomePack), SUPER BEGINNER's toys in place of the cars (TECHNICAL
// 15), the special cars' camera, and the cars' live shadows (TECHNICAL 5d).
// One RaceExtras a scene (Scene::extras, reused with the scene): what the
// board gave for that picture; one RaceState a window or headless run: what
// is kept from picture to picture (the walk's thread only, but car_shadow).
#pragma once
#include "core/video/scene_extras.h"
#include "../scud/scud_bowling.h"
#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

namespace m3 {

struct DomePack;

struct RaceState {
    // the setting "Car shadow" (TECHNICAL 5d; set by the window's thread, read
    // once a walk): 0 the arcade's (a flat patch under the AI cars, none under the
    // player's), 1 and 2 live shadows under every car (2: high) in its place
    std::atomic<int> car_shadow{0};
    // the setting "Reflections" (the same way): the course in the cars' paint and glass
    std::atomic<bool> reflections{false};
    // the setting "Wet road" (the same way): the ground mirrors what stands over it (core TECHNICAL 5u)
    std::atomic<bool> wet_road{false};
    // the setting "Full sunlight" (the same way): sun and ambient light together past 1, as on the
    // board (TECHNICAL "Daytona's light past white"); off: held at 1, darker roads
    std::atomic<bool> full_sun{true};
    std::atomic<bool> window_glare{true};   // the sky's shine on the cars' windows (SceneExtras::plain_glass when off)
    // the setting "Headlights" (the same way): the cars' lamps light their way where a Scud course is dark (core TECHNICAL 5v)
    std::atomic<bool> headlights{false};
    // a Scud pack's light (TECHNICAL 5d): the settings "Baked light" (cars
    // and scenery take the light baked in the pack) and "Flame light" (the
    // flames light what is near them); set by the window's thread, read once a walk
    std::atomic<bool> baked_light{true}, flame_light{true};
    bool baked_on = true, flames_on = true;   // the two, this walk

    uint32_t picture = 0, last_picture = 0;   // SceneExtras::begin's count
    // SUPER BEGINNER's toys a picture or a few ago (TECHNICAL 15 "Toys kept"):
    // each car's world matrix when its toy was last drawn, less its place then
    struct ToyMemo { float m[12]; uint32_t build = 0; bool ok = false; };
    ToyMemo toy_memo[64];
    // the player's toy (SB's specials) in view space at its last picture, less
    // the camera shift (viewport_begin): where Daytona's own camera has it
    float player_toy_at[3] = {0, 0, 0};
    uint32_t player_toy_build = ~0u;
    bool player_toy_pushed = false;   // this viewport's eye pushed out from the player's toy (the goal's orbit): it is never hidden
    // viewports (their first nodes) found holding the player's car, this picture
    // and the last: PE's fence range is not given to a pack there (the Hornet's
    // parts are loaded into it: bug 23, TECHNICAL 15 "The Hornet's body on Scud's courses")
    uint32_t car_tops[2][16] = {};   // (up to 11 seen)
    uint64_t toys_drawn = 0;          // this viewport's toys (by Daytona's car number)
    bool toy_parent_ok = false;       // toy_parent: this viewport's world -> view (where its AI cars were)
    float toy_parent[4][4] = {};
    // SB's cat special: the player's distance travelled (its poses in turn)
    float travelled = 0;
    uint32_t counted = ~0u;
    int live = 0;                     // car_shadow, this walk
    bool reflect = false;             // reflections, this walk
    bool wet = false;                 // wet_road, this walk
    bool full = true;                 // full_sun, this walk
    bool lamps = false;               // headlights, this walk
    bool follow = false;              // motion blur (Scene::blurred), this walk: the player's car marked
    // live shadows and reflections, this walk: the places (world) of the cars, and the nodes that
    // may be theirs: what each made (Scene's instances), its place in the world and in view space
    struct CarPlace { float at[3], up[3], along[3]; };   // up, along: the car's own, unit
    struct CarPart { float at[3], view[3], up[3], along[3]; uint32_t first, count; };
    std::vector<CarPlace> car_places;
    bool player_placed = false;   // the player's car is among them,
    size_t player_at = 0;         // here
    std::vector<CarPart> car_parts;
    bool part_open = false;           // the node being walked is one (its count at after_car_node)
    bool part_player = false;         // rigid, at the player's place: its car if it is a whole body
    float world_view[4][3] = {};      // the cars' world -> view space
    bool have_view = false;
    float sun[3] = {};                // towards the sun, world space, eased from picture to picture
    uint32_t sun_picture = ~0u;
};

struct RaceExtras final : SceneExtras {
    const DomePack* pack = nullptr;   // the dome or a Scud pack, or null
    std::shared_ptr<const DomePack> pack_hold;   // keeps a pack loaded in the window alive while this scene is shown
    // set by the walk when the pack has a sky layer (DomePack::sky_art): the
    // layer's x scroll for this camera, as the recorded game sets it
    // (0-511); -1 none (draw_sky)
    mutable int sky_x = -1;
    RaceState* st = nullptr;
    // objects of our own drawn with the pack's memories at world matrices (the
    // bowling pins, scud_bowling.h; the roadside signs, scud_signs.h; SB's cat and rat; the tank's shell); the
    // pack's recorded objects of the nodes `objects_hide` are then left out
    std::vector<bowling::Object> objects;
    std::vector<uint32_t> objects_hide;
    // SUPER BEGINNER's toys (TECHNICAL 15): Daytona's cars' places (by car
    // number, 0 the player's); with a pack holding toys, the AI cars found at
    // these places are drawn as its recorded cars
    std::vector<float> toy_cars;   // 6 floats a car: x, y, z now, x, y, z a picture ago (bowling::car_places)
    std::vector<float> toy_lifts;  // 2 floats a car: Daytona's crash clip's lift now, a picture ago (bowling::car_lifts)
    // the player's car (0) drawn as this toy kind too (SB's special cars:
    // scud_graft::Hook::special_now; the pack's kinds 0 bus .. 3 rocket); -1 Daytona's own
    int player_toy = -1;
    // the race is over (PE's game mode 0x105005 at 0x12 on: GOAL!, the
    // results): the goal's orbit round the player's toy pushed out (TECHNICAL 15)
    bool player_toy_goal = false;
    // the rocket special boosting (scud_graft::Hook::boosting): its flame
    // drawn with it (DomePack::TOY_FLAME, a frame of it each picture)
    bool player_boost = false;
    // Scud's LED lap board on a grafted course (DomePack::board_now): the
    // player's laps done, plus one past half the lap (-1: the board as
    // recorded; scud_graft::Hook::lap_board), and the race's laps
    int board_done = -1, board_laps = 0;
    uint64_t board_frame = 0;
    // the player's car (Daytona's car 0; TECHNICAL 5d "The cars' live
    // shadows"): x, y, z now and a picture ago (bowling::car_places, 1 car);
    // empty: not known (Scud Race itself, .pic snapshots)
    std::vector<float> player_car;
    bool attract = false;   // PE's attract is on (its own models kept in the dome: DomePack::at_node)
    bool challenge = false; // PE's CHALLENGE (course 0) is raced: its tunnel and its map kept in the dome
    // with the setting "Headlights": 6 floats a car, by car number (0 the player's): its place, its way ahead (bowling::car_ways)
    std::vector<float> lamp_cars;

    void begin(uint32_t picture) const override;
    At at_node(NodeAsk&) const override;
    void substitute(Scene&, const float cam[3], const float view[4][4], Substitute& out) const override;
    void viewport_light(int pri, ViewportLight&) const override;
    void lights(const float wv[4][4], int pri, std::vector<float>& out) const override;
    bool car_light(const CarNode&, float& sun, float& amb) const override;
    void viewport_begin(int pri, float eye[3]) const override;
    void viewport_end(SceneDraw&) const override;
    Car at_car_node(const CarNode&, SceneDraw&) const override;
    void after_car_node(const CarNode&, uint32_t vertices, SceneDraw&) const override;
    void built(Scene&) const override;
    bool light_past_white() const override { return !st || st->full; }
    bool plain_glass() const override { return st && !st->window_glare; }
    bool keep_hidden() const override { return st && st->live > 0; }   // whole cars cast, not only the sides the eye sees

private:
    static constexpr float LIVE_STRENGTH = 0.5f;   // the light a live shadow takes
    static constexpr float LIVE_CONTACT = 0.8f;   // the same right under a car
    static constexpr float LAMPS_WITHIN = 90.0f;   // lamps of cars further off are not seen on the road
    static constexpr size_t LAMPS_MOST = 5;        // cars
    void add_lamps(const float wv[4][4], std::vector<float>& out) const;
    static constexpr float CAR_HALF_WIDTH = 1.0f, CAR_HALF_LENGTH = 2.5f;
    static constexpr float LIVE_RANGE = 64.0f;   // units from the eye: the game draws its own no further than ~65, and with it says no more where its cars are
    // the game draws its cars 0.15 above the road, tyres and all (its painted
    // patch, up there with them, hides it): with live shadows they are set down
    static constexpr float LIVE_DROP = 0.14f;
    bool live_shadow_node(const CarNode&, SceneDraw&) const;
    int toy_car_at(const float* t) const;   // Daytona's car (toy_cars) at this world place, or -1
    void draw_toy(int car, SceneDraw&) const;
    void toy_drawn_at(int n, const float own[4][4], const float parent[4][4]) const;
};

// the scene's RaceExtras (made the first time), set as its extras
RaceExtras& race_extras(Scene&);
// the scene's RaceExtras if it has them, else null
const RaceExtras* race_extras(const Scene&);

} // namespace m3
