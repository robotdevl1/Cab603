#pragma once
// Scud Race's roadside signs, knocked over in Daytona 2 (issue #9; TECHNICAL
// 15 "The roadside signs"). Scud's program keeps them as loose bodies that
// every car pushes; Daytona's program knows nothing of them, and the scenery
// pack only holds them as Scud's own cars left them in its recording. So this
// is our own: the signs' places and shapes read from the player's Scud ROM as
// the course is grafted, simple rigid bodies pushed by Daytona's cars, drawn
// with Scud's models from the pack (its recorded signs left out).
#include "scud_bowling.h"
#include <array>
#include <cstdint>
#include <vector>

namespace m3 {
class Model3;

namespace signs {

struct Kind {
    uint32_t node = 0;       // its model (a node in the pack's memories)
    uint32_t sound = 0;      // Scud's sound command when the player's car hits it
    float inertia[3] = {};   // moments about the centre of mass, a unit of mass
    float bounce = 0, friction = 0;
    float middle[3] = {};    // the centre of mass, from the model's origin
    std::vector<std::array<float, 3>> points;   // its corners, from the centre of mass
    std::vector<std::array<float, 3>> touch;    // and places between them: what a car may touch
};
struct Place { int kind = 0; float m[12] = {}; };   // where one stands (rows x, y, z, the model's origin)
struct Quad { float x[4], z[4], y[4]; };            // a road polygon (its corners in order)
// what a course has, from Scud's program ROM (empty: none, or not Scud's ROM as known)
struct Layout {
    std::vector<Kind> kinds;
    std::vector<Place> places;
    std::vector<Quad> ground;
    std::vector<uint32_t> nodes;   // the kinds' models (left out of the pack's recorded objects)
};
Layout read(const std::vector<uint8_t>& scud, int course, uint32_t quads, uint32_t quad_count);

struct Body {
    int kind = 0;
    float at[3] = {};        // the centre of mass, world
    float rot[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};   // rows: its x, y, z in world
    float vel[3] = {}, spin[3] = {};   // units and radians a second
    bool asleep = true;      // at rest: not moved until touched
    bool gone = false;       // fallen off the world
    int still = 0;           // frames it has been slow
    int hushed = 0;          // frames until it sounds again
};
struct Car { float at[3], ahead[3], up[3], side[3], vel[3]; };   // place now, axes, velocity (units a second)

class Game {
public:
    void reset(const Layout& l);      // every sign standing
    // one board frame on this course: Daytona's cars read from its RAM, the
    // signs pushed and moved; the sounds of the player's hits added to `sounds`
    void frame(const Model3& b, const Layout& l, std::vector<uint32_t>& sounds);
    // the same with the cars given (car 0 the player's); true: the player hit one
    bool step(const Layout& l, const std::vector<Car>& cars, std::vector<uint32_t>& sounds);
    void objects(const Layout& l, std::vector<bowling::Object>& out) const;
    std::vector<Body> bodies;
private:
    std::vector<float> last;          // the cars' places a frame ago
};

} // namespace signs
} // namespace m3
