#pragma once
// SUPER BEGINNER's bowling pins, played in Daytona 2 (TECHNICAL 15 "The
// bowling game in Daytona"). Scud Race has ten pins on that course that the
// player's car knocks down, a ball a lap, scored as ten-pin bowling. Daytona's
// program knows nothing of them, so this is our own: pins with simple rigid
// body physics against Daytona's player car, a pinsetter, the score. Drawn
// with Scud's pin model from the scenery pack (node PIN_NODE) at our
// matrices; the pack's recorded pins are left out.
#include <cstdint>
#include <memory>
#include <vector>

namespace m3 {
class Model3;

namespace bowling {

constexpr uint32_t PIN_NODE = 0x4A518;   // Scud's pin model (a node in the pack's memories)
constexpr int COURSE = 4;                // Scud's SUPER BEGINNER (scud_graft course numbers)

struct Pin {
    float pos[3] = {};      // the pin's foot (its model's origin), world
    float rot[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};   // rows: the pin's x, y (its long axis), z in world
    float vel[3] = {};      // of the centre of mass, units a second
    float spin[3] = {};     // angular velocity, world, radians a second
    bool standing = true;   // still upright where it was set (counted as standing)
    bool shown = true;      // drawn (fallen pins are swept away before the next ball)
    bool asleep = true;     // at rest: not simulated until touched
    int still = 0;          // frames it has been slow (asleep after 30)
};

// what the screen shows of the game (a copy handed to the picture thread)
struct Hud {
    bool on = false;
    uint16_t standing = 0;   // pin map: bit i lit = pin i standing
    enum Message { NONE, STRIKE, SPARE, LEFT, GUTTER, MISS };
    int message = NONE;      // after a ball, for SHOW_FRAMES
    int value = 0;           // LEFT: pins left
    int age = 0;             // frames since the message came
    int score = 0;           // the score so far (complete frames, bonuses as far as known)
    int frame = 1;           // the bowling frame being played (1..10)
    // Scud's own pin map art from the scenery pack (DomePack::hud_art: width,
    // height, the lane, the pin tile); none: our own drawn map
    std::shared_ptr<const std::vector<uint32_t>> art;
    bool mirror = false;     // a mirrored race: the pins left to right turned round (as Scud's 0x4E744)
    // the tank special's hit counters (Scud's row at the bottom; plan step
    // 5g): on in an SB race with the tank, with or without the pins' parts;
    // the counts on rocket cars, tanks and buses; the row's art (DomePack::hit_art)
    bool hits_on = false;
    uint8_t hits[3] = {};
    std::shared_ptr<const std::vector<uint32_t>> hit_art;
    bool shown() const { return on || (hits_on && hit_art); }
};
// the overlay drawn over the tile layers (ours: our own letters), `width` x 384,
// the 4:3 picture in its middle; the pin map at the left edge
void draw_hud(const Hud& h, uint32_t* rgba, int width);
// ten-pin score of these balls (pins down each), and the frame now (1..10, 11: the game is over)
int score_of(const std::vector<int>& balls, int* frame_now = nullptr, bool* next_full = nullptr);   // next_full: the next ball meets all ten

// one object for the scene: a node of the pack's memories and its world matrix (rows x, y, z, translation)
// (home: where the pack recorded it standing, whose baked light it keeps)
struct Object { uint32_t node; float m[12]; float home[3] = {}; bool has_home = false; };

// Daytona's cars' places for the toys drawn in their place (Scene::toy_cars;
// TECHNICAL 15): by car number (0 the player's) x, y, z now and x, y, z at the
// last call (`last` kept by the caller: the display list may show a car where
// it was a frame earlier); `cars` the first so many (1: the player's alone,
// Scene::player_car)
void car_places(const Model3& b, std::vector<float>& out, std::vector<float>& last, uint32_t cars = 40);
// the lift of Daytona's crash clip over each car's place (car +0x90 while its
// frames +0x8C run, else 0; TECHNICAL 15 "Daytona's crash flip"): 2 floats a
// car, now and at the last call (`last` kept by the caller)
// each car's place and its way ahead (from its pitch and yaw, car +0x28, +0x2A): 6 floats a car, by car number (its headlights)
void car_ways(const Model3& b, std::vector<float>& out, uint32_t cars = 40);
void car_lifts(const Model3& b, std::vector<float>& out, std::vector<float>& last, uint32_t cars = 40);

class Game {
public:
    Game() { reset(); }
    void reset();                         // a new game: all ten pins set, the score cleared
    // one board frame: the player's car read from Daytona's RAM, the pins moved
    void frame(const Model3& b);
    // the pins as objects for the scene
    void objects(std::vector<Object>& out) const;
    Hud hud() const;
    std::shared_ptr<const std::vector<uint32_t>> art;   // Scud's pin map art (set by the caller from the pack)

    Pin pins[10];
    // the pinsetter: pins held up; lowered as the car comes; down (the ball);
    // a look at the result; lifted (the fallen swept away)
    enum Phase { UP, LOWER, DOWN, SHOW, LIFT };
    Phase phase = UP;
    uint32_t phase_at = 0;                // frames in this phase
    std::vector<int> balls;               // pins down by each ball so far
    int frame_ball = 0;                   // 0: the frame's first ball next, 1: its second
    int last_ball = 0, last_left = 0;     // the last ball: pins down, pins left standing
    int last_message = Hud::NONE;
    int dance = -1;                       // frames since a strike: six of Scud's figures hop in a row on the deck (-1: none)
private:
    void set_pins(bool all);              // pins held up at their places (all: the ten; else those standing)
public:
    bool upright(int i) const;            // pin i still stands near its place
private:
    void step(const float car[3], const float car_vel[3], bool car_known);
    float car_prev[3] = {};
    bool have_prev = false;
};

} // namespace bowling
} // namespace m3
