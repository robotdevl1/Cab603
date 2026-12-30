// A Scud Race Plus course in Daytona USA 2's program: see scud_graft.h and
// TECHNICAL.md 15. Our code (MIT); a port of tools/dev/scud_course.py graft.
#include "scud_graft.h"
#include "../daytona/d2_board.h"
#include "core/board/model3.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <set>

static bool lane_print() { static const bool p = getenv("M3_PRINT_LANE") != nullptr; return p; }   // debug: the lane, and where the car is taken into it

namespace m3::scud_graft {
namespace {

constexpr uint32_t BASE = 0xFF800000;
constexpr uint32_t PE_DIR = 0xFF800000, SCUD_DIR = 0xFFA00000;
constexpr uint32_t PIT_ZONES = 0xFFEC0638;   // per course a pointer to its pit-entry zone (program RAM 0xC0638 after boot)
// Daytona's pit tables (TECHNICAL 15 "Scud's pits"): program RAM, boot copies of ROM 0xFFE00000 +
// address, per course (0x105FC4) a pointer: the path (0x18-byte Hermite points: x, z, tangent dx,
// dz, length to the next, 0xFFFF0000 on the last), the boxes (12 bytes: x, z, flags; 8) and their
// linked variant, the exit paths, a halfword per course: the lane's direction along z (0x88E88 makes
// it (0, +-30); Daytona's local paths into and out of a box (0xE18DC, 0xE18EC) turn with it)
constexpr uint32_t NEAR_EFFECT_BRANCH = 0x47124;   // program RAM: `beq` past "course 1?" of the effect at 0x470D4
constexpr uint32_t PIT_RAM = 0xC0638;
constexpr uint32_t PIT_PATHS = 0xE1884, PIT_BOXES = 0xE18B4, PIT_BOXES_LINKED = 0xE18C8, PIT_SIDE = 0xE1910;
constexpr uint32_t PIT_EXITS = 0xE1894, PIT_EXITS_B = 0xE18A4;   // the exit path from the boxes, by the box's flag half (+8)
constexpr double PIT_AUTO = 70;   // units of AUTO DRIVE from 40 past the box (scud_course.py's too)
// per course a list (by car +0xF56) of local paths into a box and out of it, in world axes about the
// box (x mirrored by the box's flag bit 0): BEGINNER's run +z with the boxes on +x
constexpr uint32_t PIT_INTO = 0xE18DC, PIT_OUTOF = 0xE18EC;
constexpr uint32_t PE_RAM_ROM = 0xFFE00000, PE_BOXES_BEGINNER = 0xFFEE19F0;
// Scud's (program RAM, ROM + 0xFFF10000): per course a pointer to eight box paths (16-byte points:
// x, z, speed, height; the stop the first of speed 0), and per course its exit line (x, mode)
constexpr uint32_t SCUD_PIT_PATHS = 0x62DCC, SCUD_PIT_EXIT = 0x64FB4;
// the HUD map (routine 0x64780): per course 0x18 bytes from 0xCF950 (a boot
// copy of ROM 0xFFECF950): node number, a float, the scale, the centre x, y,
// z it turns about; BEGINNER's at +0x18. Daytona's scale times its road's
// diagonal is ~3000 on all three courses, the centre its bounding box's.
constexpr uint32_t MAP_RAM = 0xCF968 + 8;
// the time a race starts with and what each checkpoint adds (TECHNICAL 15
// "Checkpoints and time"). PE: a 0x80-byte record per course at program RAM
// 0xDA11C (a boot copy of ROM 0xFFEDA11C; BEGINNER's at +0x80): +8 four
// (start, per lap) pairs by difficulty (0x1001A1), +0xC the checkpoints (a
// count, then count - 1 road segments; the line is the last); a checkpoint
// passed adds the word at 0x106254, worked out at the race start from them.
// Scud: its records at program RAM 0x40D0C (ROM +0x710000), +8 time lists by
// race length and difficulty (entry 0 the start, entry k what the k-th
// checkpoint adds), +0xC checkpoints in PE's form.
constexpr uint32_t PE_REC = 0xFFEDA19C, PE_REC_RAM = 0xDA19C;
constexpr uint32_t SCUD_REC = 0x40D0C, SCUD_RAM_ROM = 0xFFF10000;
constexpr uint32_t CHECK_ADD = 0x106254, DIFFICULTY = 0x1001A1, LINKED = 0x105072, COURSE_NOW = 0x105FC4;
constexpr uint32_t PE_CAR_CURSOR = 0x500340;   // the car under the car select's cursor: 0 EASY, 1 NORMAL, 2 HARD, 3 SPECIAL
constexpr uint32_t PE_SELECT_PHASE = 0x500337; // in step 0x0c: 2 the wait, 3 the car select, 4 picked, 5 AT/MT, 7 after
constexpr float MAP_SPAN = 3000.0f;
// program RAM: laps by course in a normal race (byte, index 0x105FC4; from the
// EEPROM), the start kind by course (8 bytes; +4 rolling start), the start
// grid by course (pointers to 8-byte records per car)
constexpr uint32_t RACE_LAPS = 0x105FCC, START_KIND = 0xC24AC, START_GRID = 0xD9D2C;
// the staff roll (TECHNICAL 15 "The win animation on a Scud course"), per course: pointers to its shots
// (4 bytes: first segment, blocks of 57 samples, cuts) and to its cuts' key lists, and the cuts' count
constexpr uint32_t STAFF_SHOTS = 0xF165C, STAFF_CUTS = 0xF1798, STAFF_COUNT = 0xF1780, SEGMENTS = 0x105FB4;
constexpr uint32_t STAFF_SHOT_LIST = 0xF16C4, STAFF_SHOT_N = 6, STAFF_SEGMENTS = 534;   // MEDIUM's shots; its road's segments
constexpr uint32_t STAFF_CUT_LIST = 0xF1824, STAFF_CUT_N = 12;   // MEDIUM's cuts (pointers to keys)
// MEDIUM's cuts with a camera beside its own road (2 and 11, 15-17 units off it: inside Scud's banks) or
// at a fixed place (6): others of Daytona's in their place, as long, that go with the car
constexpr std::pair<uint32_t, uint32_t> STAFF_SWAPS[] = {{2, 0xF36AC}, {6, 0xF1E10}, {11, 0xF35A8}};
constexpr uint32_t AI_ACCEL_GAIN = 0xDA4F0;   // a float in the program: the AI cars' acceleration gain (read at 0x2e038, 0x731f4)
// the AI's pace on each Scud course (BD, MEDIUM, BN, EXPERT, SB): its cars'
// top speeds (the grid records' +4), the lines' target speeds and the
// acceleration gain, each times this. Scud's MEDIUM is a climb and twisty:
// Daytona's AI, which brakes to its cap and gains speed slowly, lost ~7% to
// the player's car there (TECHNICAL 15 "MEDIUM's AI cars slow")
struct AiPace { double top, target, gain; };
constexpr AiPace AI_PACE[5] = {{1, 1, 1}, {1.15, 1.12, 2}, {1, 1, 1}, {1, 1, 1}, {1, 1, 1}};
static AiPace ai_pace(int course) {   // M3_AI_TOP / M3_AI_SCALE / M3_AI_GAIN: debug (tuning), in place of the table
    AiPace p = AI_PACE[std::clamp(course, 0, 4)];
    if (const char* e = getenv("M3_AI_TOP")) p.top = atof(e);
    if (const char* e = getenv("M3_AI_SCALE")) p.target = atof(e);
    if (const char* e = getenv("M3_AI_GAIN")) p.gain = atof(e);
    return p;
}
// runs of 0xFF in PE's program ROM
constexpr uint32_t FREE[2][2] = {{0xFFDAAF30, 0x550D0}, {0xFFF3AF20, 0x650E0}};
// Scud's quad kind (its e6) -> Daytona's attribute high byte (TECHNICAL 15): 1 road, 8 kerb,
// 5 the outer band and 6 the pit wall (BD / BN; walls in Scud too: 0x95), 2 / 10 run-off Scud's
// cars drive on (0x92, Daytona's grass, slows a car; 0x8A does not; 0x95 had made them walls);
// 9 the pit-in bar across the pit lane's mouth (driven over: the lane's own 0x8A)
uint8_t kind_attr(uint8_t k) {
    switch (k) { case 1: return 0x81; case 8: return 0x88; case 2: case 10: return 0x92; case 9: return 0x8A; default: return 0x95; }
}

uint32_t u32(const std::vector<uint8_t>& c, uint32_t a) {
    const uint8_t* p = c.data() + (a - BASE);
    return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3];
}
uint16_t u16(const std::vector<uint8_t>& c, uint32_t a) {
    const uint8_t* p = c.data() + (a - BASE);
    return uint16_t(p[0] << 8 | p[1]);
}
float f32(const std::vector<uint8_t>& c, uint32_t a) { uint32_t v = u32(c, a); float f; memcpy(&f, &v, 4); return f; }
void put32(std::vector<uint8_t>& o, uint32_t v) { o.push_back(uint8_t(v >> 24)); o.push_back(uint8_t(v >> 16)); o.push_back(uint8_t(v >> 8)); o.push_back(uint8_t(v)); }
void putf(std::vector<uint8_t>& o, float f) { uint32_t v; memcpy(&v, &f, 4); put32(o, v); }
void set32(std::vector<uint8_t>& o, size_t at, uint32_t v) { o[at] = uint8_t(v >> 24); o[at + 1] = uint8_t(v >> 16); o[at + 2] = uint8_t(v >> 8); o[at + 3] = uint8_t(v); }
// The AI's target speeds on Scud's lines made fit for Daytona's car
// (TECHNICAL 15 "AI cars at EXPERT's last corner"). A point's 4th float is
// the speed Daytona's AI aims for (units a frame, against car +0x34); over
// it the AI only lifts off and coasts. Scud's speeds through flat street
// corners are more than Daytona's car can turn at, so: each point's speed
// at most sqrt(LAT / curvature) (Menger's, of the points 2 back and 2 on,
// in x / z), then lowered ahead of a slower point by COAST a unit of the
// way, so that a coasting car meets it. Only lowered; the lines loop.
constexpr double AI_LAT = 0, AI_COAST = 0.0026;   // off (0): not shown to help; M3_AI_LAT=0.016 to try
void scale_ai_speeds(std::vector<uint8_t>& b, size_t at, uint32_t n, double k) {
    for (uint32_t i = 0; i < n; i++) {
        const size_t o = at + i * 0x1C + 12;
        uint32_t u = uint32_t(b[o]) << 24 | uint32_t(b[o + 1]) << 16 | uint32_t(b[o + 2]) << 8 | b[o + 3]; float f; memcpy(&f, &u, 4);
        f = float(f * k); memcpy(&u, &f, 4); set32(b, o, u);
    }
}
void fit_ai_speeds(std::vector<uint8_t>& b, size_t at, uint32_t n, double lat, double coast) {
    if (n < 5) return;
    std::vector<double> x(n), z(n), v(n), nv(n);
    auto rd = [&](size_t o) { uint32_t u = uint32_t(b[o]) << 24 | uint32_t(b[o + 1]) << 16 | uint32_t(b[o + 2]) << 8 | b[o + 3]; float f; memcpy(&f, &u, 4); return double(f); };
    for (uint32_t i = 0; i < n; i++) { x[i] = rd(at + i * 0x1C); z[i] = rd(at + i * 0x1C + 8); v[i] = nv[i] = rd(at + i * 0x1C + 12); }
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t a = (i + n - 2) % n, c = (i + 2) % n;
        const double ux = x[i] - x[a], uz = z[i] - z[a], wx = x[c] - x[i], wz = z[c] - z[i];
        const double cross = std::fabs(ux * wz - uz * wx);
        const double l = std::sqrt(ux * ux + uz * uz) * std::sqrt(wx * wx + wz * wz) * std::sqrt((x[c] - x[a]) * (x[c] - x[a]) + (z[c] - z[a]) * (z[c] - z[a]));
        if (l <= 0 || cross <= 0) continue;
        const double cap = std::sqrt(lat / (2 * cross / l));
        if (nv[i] > cap) nv[i] = cap;
    }
    for (int pass = 0; pass < 2; pass++)
        for (uint32_t i = n; i-- > 0;) {
            const uint32_t j = (i + 1) % n;
            const double lim = nv[j] + coast * std::sqrt((x[j] - x[i]) * (x[j] - x[i]) + (z[j] - z[i]) * (z[j] - z[i]));
            if (nv[i] > lim) nv[i] = lim;
        }
    if (getenv("M3_PRINT_AI_FIT")) { int c = 0; double lo = 9; for (uint32_t i = 0; i < n; i++) { c += nv[i] < v[i]; lo = std::min(lo, nv[i]); } fprintf(stderr, "ai fit: %u points, %d lowered, least %.3f\n", n, c, lo); }   // debug
    for (uint32_t i = 0; i < n; i++)
        if (nv[i] < v[i]) { const float f = float(nv[i]); uint32_t u; memcpy(&u, &f, 4); set32(b, at + i * 0x1C + 12, u); }
}
std::vector<uint32_t> entry(const std::vector<uint8_t>& c, uint32_t dir, int k) {
    std::vector<uint32_t> e(14);
    for (int i = 0; i < 14; i++) e[i] = u32(c, dir + 0x40 * k + 4 * i);
    return e;
}

struct Corners { float x[4], z[4]; };

// The area of a convex quad clipped to the box [x0, x1) x [z0, z1), in doubles
// with scud_course.py's operations in its order (the two stay byte-equal)
double overlap_area(const Corners& c, double x0, double z0, double x1, double z1) {
    std::vector<std::array<double, 2>> poly, out;
    for (int k = 0; k < 4; k++) poly.push_back({double(c.x[k]), double(c.z[k])});
    const struct { int ax; double edge, keep; } sides[4] = {{0, x0, 1.0}, {0, x1, -1.0}, {1, z0, 1.0}, {1, z1, -1.0}};
    for (const auto& sd : sides) {
        out.clear();
        for (size_t i = 0; i < poly.size(); i++) {
            const auto& a = poly[(i + poly.size() - 1) % poly.size()];
            const auto& b = poly[i];
            const bool ia = (a[sd.ax] - sd.edge) * sd.keep >= 0, ib = (b[sd.ax] - sd.edge) * sd.keep >= 0;
            if (ia != ib) {
                const double t = (sd.edge - a[sd.ax]) / (b[sd.ax] - a[sd.ax]);
                out.push_back({a[0] + t * (b[0] - a[0]), a[1] + t * (b[1] - a[1])});
            }
            if (ib) out.push_back(b);
        }
        poly.swap(out);
        if (poly.empty()) return 0.0;
    }
    double s = 0.0;
    for (size_t i = 0; i < poly.size(); i++) {
        const auto& a = poly[(i + poly.size() - 1) % poly.size()];
        s += a[0] * poly[i][1] - poly[i][0] * a[1];
    }
    return std::fabs(s) / 2;
}

// Scud's cell lists miss quads that reach into a cell (by up to ~5 square
// units; its cell rule truncates before the offset): Daytona's walk then finds
// no road there and the wheel drops (EXPERT's AI cars stuck, TECHNICAL 15).
// Every quad overlapping a cell of Daytona's grid (16 units from -1024) is
// added after Scud's own entries, by quad number.
void complete_cells(std::map<uint32_t, std::vector<uint16_t>>& cells, const std::vector<Corners>& corner) {
    for (size_t q = 0; q < corner.size(); q++) {
        const Corners& c = corner[q];
        double x0 = c.x[0], x1 = c.x[0], z0 = c.z[0], z1 = c.z[0];
        for (int k = 1; k < 4; k++) { x0 = std::min(x0, double(c.x[k])); x1 = std::max(x1, double(c.x[k])); z0 = std::min(z0, double(c.z[k])); z1 = std::max(z1, double(c.z[k])); }
        const int cz0 = std::max(0, int(z0 + 1024) >> 4), cz1 = std::min(127, int(z1 + 1024) >> 4);
        const int cx0 = std::max(0, int(x0 + 1024) >> 4), cx1 = std::min(127, int(x1 + 1024) >> 4);
        for (int cz = cz0; cz <= cz1; cz++)
            for (int cx = cx0; cx <= cx1; cx++) {
                const uint32_t cell = uint32_t(cx + (cz << 7));
                auto it = cells.find(cell);
                if (it != cells.end() && std::find(it->second.begin(), it->second.end(), uint16_t(q)) != it->second.end()) continue;
                if (overlap_area(c, cx * 16.0 - 1024, cz * 16.0 - 1024, cx * 16.0 - 1008, cz * 16.0 - 1008) > 1e-6)
                    cells[cell].push_back(uint16_t(q));
            }
    }
}

// Daytona's e5 (side x side halfwords) and e7 (header + lists), the
// neighbour links made: an edge's neighbour shares its two corners reversed
bool build(const std::map<uint32_t, std::vector<uint16_t>>& cells, const std::vector<Corners>& corner, int side, int shift,
           std::vector<uint8_t>& g, std::vector<uint8_t>& l, std::string& err) {
    const float half = float(side) * 8.0f;
    l.clear();
    put32(l, 0); putf(l, half); putf(l, 2 * half); putf(l, float(side)); putf(l, 16.0f);
    put32(l, uint32_t(shift)); put32(l, uint32_t(side - 1)); put32(l, 4);
    std::vector<uint32_t> grid(size_t(side) * side, 0);
    for (auto& [cell, qs] : cells) {
        grid[cell] = uint32_t(l.size() / 8);
        if (grid[cell] > 0xFFFF) { err = "scud graft: lists too long for halfword indexes"; return false; }
        put32(l, uint32_t(qs.size())); put32(l, cell);
        for (size_t a = 0; a < qs.size(); a++) {
            const Corners& ca = corner[qs[a]];
            int nib[4], link[4];
            for (int k = 0; k < 4; k++) {
                const int k1 = (k + 1) & 3;
                int hb = -1, hj = -1;
                if (!(ca.x[k] == ca.x[k1] && ca.z[k] == ca.z[k1])) {
                    for (size_t b = 0; b < qs.size() && hb < 0; b++) {
                        if (b == a) continue;
                        const Corners& cb = corner[qs[b]];
                        for (int j = 0; j < 4; j++) {
                            const int j1 = (j + 1) & 3;
                            if (cb.x[j] == ca.x[k1] && cb.z[j] == ca.z[k1] && cb.x[j1] == ca.x[k] && cb.z[j1] == ca.z[k]) { hb = int(b); hj = j; break; }
                        }
                    }
                }
                nib[k] = hb >= 0 ? hj : 0xF;
                link[k] = hb >= 0 ? hb : 0xFF;
                if (link[k] > 0xFF) { err = "scud graft: a cell list over 255 quads"; return false; }
            }
            l.push_back(uint8_t(qs[a] >> 8)); l.push_back(uint8_t(qs[a]));
            l.push_back(uint8_t(nib[0] << 4 | nib[1])); l.push_back(uint8_t(nib[2] << 4 | nib[3]));
            for (int k = 0; k < 4; k++) l.push_back(uint8_t(link[k]));
        }
    }
    g.clear();
    for (uint32_t v : grid) { g.push_back(uint8_t(v >> 8)); g.push_back(uint8_t(v)); }
    return true;
}

}  // namespace

// Daytona's pit for Scud's course (the same work as scud_course.py's pit_tables, byte-equal: doubles,
// in its order): the entry zone, the path, the boxes as bytes and the side; false where Scud has none
constexpr double LANE_HALF = 10;   // a pit lane's floor: quads this near its middle (scud_course.py's too)
struct Pit {
    std::vector<uint8_t> zone, path, boxes, exit[8]; std::vector<uint8_t> local[2][3]; int16_t side = 1;
    std::vector<std::pair<float, float>> lane;   // the lane's middle, (x, z): Scud's box 7 path, the walk, the join
    std::vector<uint8_t> ground;                 // 1 per road quad that is the lane's own ground (kind 10)
    std::vector<uint8_t> floor;                  // 1 per road quad on the lane itself: kind 10 within LANE_HALF of its middle
    std::vector<std::array<float, 9>> walls;     // the walls (kinds 5, 6) by the lane: four (x, z) corners, height
};
bool pit_tables(const std::vector<uint8_t>& pe, const std::vector<uint8_t>& s, const std::vector<uint32_t>& se, int course,
                uint32_t nq, Pit& out) {
    using P = std::pair<double, double>;
    auto sram = [&](uint32_t a) { return u32(s, SCUD_RAM_ROM + a); };
    auto sramf = [&](uint32_t a) { return double(f32(s, SCUD_RAM_ROM + a)); };
    const double ex = sramf(SCUD_PIT_EXIT + 8 * course);
    const uint32_t mode = sram(SCUD_PIT_EXIT + 8 * course + 4);
    if (mode > 1) return false;
    auto kind = [&](uint32_t i) { return s[se[6] - BASE + i]; };
    std::vector<std::array<P, 4>> quads(nq);
    for (uint32_t i = 0; i < nq; i++)
        for (int k = 0; k < 4; k++) quads[i][k] = {f32(s, se[8] + i * 0x40 + 8 * k), f32(s, se[8] + i * 0x40 + 8 * k + 4)};
    // the entry: the kind 9 bar's outline, counter-clockwise (a convex hull, collinear points dropped)
    std::vector<P> pts;
    for (uint32_t i = 0; i < nq; i++) if (kind(i) == 9) for (const P& p : quads[i]) pts.push_back(p);
    std::sort(pts.begin(), pts.end());
    pts.erase(std::unique(pts.begin(), pts.end()), pts.end());
    std::vector<P> bar;
    if (pts.size() >= 3) {
        auto cross = [](const P& o, const P& a, const P& b) { return (a.first - o.first) * (b.second - o.second) - (a.second - o.second) * (b.first - o.first); };
        std::vector<P> lo, hi;
        for (const P& p : pts) {
            while (lo.size() >= 2 && cross(lo[lo.size() - 2], lo.back(), p) <= 0) lo.pop_back();
            lo.push_back(p);
        }
        for (auto it = pts.rbegin(); it != pts.rend(); ++it) {
            while (hi.size() >= 2 && cross(hi[hi.size() - 2], hi.back(), *it) <= 0) hi.pop_back();
            hi.push_back(*it);
        }
        bar.assign(lo.begin(), lo.end() - 1);
        bar.insert(bar.end(), hi.begin(), hi.end() - 1);
    }
    if (bar.size() != 4) return false;
    // Scud's eight box paths: the stops are the boxes; box 7's points at full speed the lane
    const uint32_t table = sram(SCUD_PIT_PATHS + 4 * uint32_t(course));
    std::vector<P> boxes, lane;
    for (uint32_t b = 0; b < 8; b++) {
        const uint32_t p = sram(table + 4 * b);
        bool stop = false;
        for (uint32_t i = 0; i < 32 && !stop; i++) {
            const double x = sramf(p + 16 * i), z = sramf(p + 16 * i + 4), v = sramf(p + 16 * i + 8);
            if (b == 7 && v >= 150 && (lane.empty() || lane.back() != P{x, z})) lane.push_back({x, z});
            if (v == 0) { boxes.push_back({x, z}); stop = true; }
        }
        if (!stop) return false;
    }
    if (lane.size() < 2) return false;
    // on along the lane (kind 10) past the boxes to the line (scud_course.py's comments)
    std::vector<uint32_t> on_lane, ground;
    std::vector<std::array<double, 4>> bbox(nq);
    for (uint32_t i = 0; i < nq; i++) {
        if (kind(i) == 10) on_lane.push_back(i);
        if (kind(i) != 5 && kind(i) != 9) ground.push_back(i);
        double x0 = quads[i][0].first, x1 = x0, z0 = quads[i][0].second, z1 = z0;
        for (const P& p : quads[i]) { x0 = std::min(x0, p.first); x1 = std::max(x1, p.first); z0 = std::min(z0, p.second); z1 = std::max(z1, p.second); }
        bbox[i] = {x0, x1, z0, z1};
    }
    auto in_quad = [&](uint32_t i, double x, double z) {
        bool pos = false, neg = false;
        for (int k = 0; k < 4; k++) {
            const P& a = quads[i][k]; const P& b = quads[i][(k + 1) & 3];
            if (a.first == b.first && a.second == b.second) continue;
            const double v = (b.first - a.first) * (z - a.second) - (b.second - a.second) * (x - a.first);
            pos |= v > 0; neg |= v < 0;
        }
        return !(pos && neg);
    };
    auto inside = [&](const std::vector<uint32_t>& which, double x, double z) {
        for (uint32_t i : which) {
            const auto& b = bbox[i];
            if (b[0] <= x && x <= b[1] && b[2] <= z && z <= b[3] && in_quad(i, x, z)) return true;
        }
        return false;
    };
    const uint32_t lp = u32(s, se[1]), ln = u32(s, se[1] + 4);
    if (!ln) return false;
    std::vector<P> ai(ln);
    for (uint32_t k = 0; k < ln; k++) ai[k] = {f32(s, lp + 0x1C * k), f32(s, lp + 0x1C * k + 8)};
    auto sq = [](double v) { return v * v; };
    auto nearest = [&](double x, double z) {
        uint32_t best = 0; double bd = 0;
        for (uint32_t k = 0; k < ln; k++) {
            const double d = sq(ai[k].first - x) + sq(ai[k].second - z);
            if (k == 0 || d < bd) { bd = d; best = k; }
        }
        return best;
    };
    auto on = [&](uint32_t k, double x, double z, double d) {   // the first point from k on at least d units from (x, z)
        for (uint32_t j = 0; j < ln; j++) {
            const uint32_t i = (k + j) % ln;
            if (sq(ai[i].first - x) + sq(ai[i].second - z) >= d * d) return i;
        }
        return k;
    };
    auto join = [&](double x, double z) { const uint32_t n = nearest(x, z); return on(n, ai[n].first, ai[n].second, 40.0); };   // 40 units on from the nearest
    auto target = [&](double x, double z) { return ai[join(x, z)]; };
    auto clear = [&](double x, double z, const P& t) {
        const int n = int(std::sqrt(sq(t.first - x) + sq(t.second - z))) + 1;
        for (int j = 0; j <= n; j++)
            if (!inside(ground, x + (t.first - x) * j / n, z + (t.second - z) * j / n)) return false;
        return true;
    };
    const double ax = lane[lane.size() - 2].first, az = lane[lane.size() - 2].second, bx = lane.back().first, bz = lane.back().second;
    const double dl = std::sqrt(sq(bx - ax) + sq(bz - az));
    double dx = (bx - ax) / dl, dz = (bz - az) / dl;
    const double t7 = (boxes[7].first - bx) * dx + (boxes[7].second - bz) * dz;
    double px = bx + dx * (t7 + 16), pz = bz + dz * (t7 + 16);
    const double ox = px, oz = pz, odx = dx, odz = dz;   // the walk's start and the lane's direction there
    std::vector<P> walk = {{px, pz}};
    auto out_of = [&](double x) { return mode == 1 ? x < ex : x > ex; };
    for (int step = 0; step < 120; step++) {
        if (out_of(px) && clear(px, pz, target(px, pz))) break;
        const double qx = px + dx * 8, qz = pz + dz * 8, nx = -dz, nz = dx;
        double l = 0, r = 0;
        while (l < 24 && inside(on_lane, qx + nx * (l + 0.5), qz + nz * (l + 0.5))) l += 0.5;
        while (r < 24 && inside(on_lane, qx - nx * (r + 0.5), qz - nz * (r + 0.5))) r += 0.5;
        if (l == 0 && r == 0 && !inside(on_lane, qx, qz)) break;
        const double sh = std::max(-2.0, std::min(2.0, (l - r) / 2));
        const double cx = qx + nx * sh, cz = qz + nz * sh;
        const double cl = std::sqrt(sq(cx - px) + sq(cz - pz));
        const double ux = dx + (cx - px) / cl, uz = dz + (cz - pz) / cl;
        const double ul = std::sqrt(ux * ux + uz * uz);
        dx = ux / ul; dz = uz / ul;
        px = cx; pz = cz;
        if (step % 2 == 1) walk.push_back({px, pz});
    }
    if (walk.back() != P{px, pz}) walk.push_back({px, pz});
    std::vector<P> path = lane;
    path.insert(path.end(), walk.begin(), walk.end());
    // the end on the AI line: the join, then 40 and 80 units on (Daytona hands the car back as its last
    // segment starts: so on the road, along it)
    const uint32_t kj = join(px, pz);
    const uint32_t k2 = on(kj, ai[kj].first, ai[kj].second, 40.0);
    const uint32_t k3 = on(k2, ai[k2].first, ai[k2].second, 40.0);
    path.push_back(ai[kj]);
    path.push_back(ai[k2]);
    path.push_back(ai[k3]);
    for (P& p : path) p = {double(float(p.first)), double(float(p.second))};
    out = Pit{};
    for (size_t i = 0; i + 2 < path.size(); i++) out.lane.push_back({float(path[i].first), float(path[i].second)});   // up to the join
    out.ground.assign(nq, 0);
    for (const uint32_t i : on_lane) out.ground[i] = 1;
    {   // the lane itself: kind 10 lies all round the course, most of it run-off. Its quads whose middle is
        // near the line from the bar along the lane to the join
        std::vector<P> mid{{(((bar[0].first + bar[1].first) + bar[2].first) + bar[3].first) / 4,
                            (((bar[0].second + bar[1].second) + bar[2].second) + bar[3].second) / 4}};
        mid.insert(mid.end(), path.begin(), path.end() - 2);
        out.floor.assign(nq, 0);
        for (const uint32_t i : on_lane) {
            const double x = (((quads[i][0].first + quads[i][1].first) + quads[i][2].first) + quads[i][3].first) / 4;
            const double z = (((quads[i][0].second + quads[i][1].second) + quads[i][2].second) + quads[i][3].second) / 4;
            for (size_t k = 0; k + 1 < mid.size() && !out.floor[i]; k++) {
                const double ax = mid[k].first, az = mid[k].second, dx = mid[k + 1].first - ax, dz = mid[k + 1].second - az;
                const double l2 = sq(dx) + sq(dz);
                const double t = l2 > 0 ? std::clamp(((x - ax) * dx + (z - az) * dz) / l2, 0.0, 1.0) : 0.0;
                if (sq(x - (ax + dx * t)) + sq(z - (az + dz * t)) <= LANE_HALF * LANE_HALF) out.floor[i] = 1;
            }
        }
    }
    // the walls within 40 units of the lane's box (finish_in_lane: what lies between a finished car and its aim)
    {
        double x0 = 1e30, x1 = -1e30, z0 = 1e30, z1 = -1e30;
        for (const auto& p : out.lane) { x0 = std::min(x0, double(p.first)); x1 = std::max(x1, double(p.first)); z0 = std::min(z0, double(p.second)); z1 = std::max(z1, double(p.second)); }
        for (uint32_t i = 0; i < nq; i++) {
            if (kind(i) != 5 && kind(i) != 6) continue;
            const auto& b = bbox[i];
            if (b[1] < x0 - 40 || b[0] > x1 + 40 || b[3] < z0 - 40 || b[2] > z1 + 40) continue;
            std::array<float, 9> w;
            for (int k = 0; k < 4; k++) { w[2 * k] = float(quads[i][k].first); w[2 * k + 1] = float(quads[i][k].second); }
            w[8] = f32(s, se[8] + i * 0x40 + 0x34);   // its height (as the levels' split below)
            out.walls.push_back(w);
        }
    }
    // grown 1.5 units out from its middle: Scud tests a wheel on the bar, Daytona the car's centre
    const double mx = (((bar[0].first + bar[1].first) + bar[2].first) + bar[3].first) / 4;
    const double mz = (((bar[0].second + bar[1].second) + bar[2].second) + bar[3].second) / 4;
    for (const P& p : bar) {
        const double gl = std::sqrt(sq(p.first - mx) + sq(p.second - mz));
        putf(out.zone, float(p.first + (p.first - mx) / gl * 1.5)); putf(out.zone, float(p.second + (p.second - mz) / gl * 1.5));
    }
    // Hermite points: the chord across each point as the tangent, as long as the shorter segment beside it
    auto hermite = [&](const std::vector<P>& q, std::vector<uint8_t>& o) {
        std::vector<double> sg;
        for (size_t i = 0; i + 1 < q.size(); i++) sg.push_back(std::sqrt(sq(q[i + 1].first - q[i].first) + sq(q[i + 1].second - q[i].second)));
        for (size_t i = 0; i < q.size(); i++) {
            const P& a = q[i ? i - 1 : 0]; const P& c = q[std::min(i + 1, q.size() - 1)];
            const double tx = c.first - a.first, tz = c.second - a.second, tl = std::sqrt(tx * tx + tz * tz);
            const double m = std::min(sg[i ? i - 1 : 0], sg[std::min(i, sg.size() - 1)]);
            const bool last = i + 1 == q.size();
            putf(o, float(q[i].first)); putf(o, float(q[i].second));
            putf(o, float(tx / tl * m)); putf(o, float(tz / tl * m));
            putf(o, last ? 0.0f : float(sg[i])); put32(o, last ? 0xFFFF0000u : 0);
        }
    };
    hermite(path, out.path);
    for (uint32_t b = 0; b < 8; b++) {
        putf(out.boxes, float(boxes[b].first)); putf(out.boxes, float(boxes[b].second));
        put32(out.boxes, u32(pe, PE_BOXES_BEGINNER + 12 * b + 8));   // BEGINNER's own boxes' flag words
    }
    out.side = boxes[7].second > boxes[0].second ? 1 : -1;   // BEGINNER's +1 runs +z
    // the exit paths, one per box (Hook::frame points Daytona's at the box of the car leaving one; the
    // program reads it each frame of the exit, phase 5): from 40 units past the box along the lane,
    // PIT_AUTO units on along the lane's walk, then a last segment of 16 straight on. Daytona drives
    // the car (AUTO DRIVE, speeding up) to the last segment's start and hands it back there, so the
    // player takes over in the lane at speed (the maintainer, 2026-12-08: ~3 s of AUTO DRIVE; before, one
    // segment and the car handed back at ~4 km/h; first, the walk to the road: ~500 units at ~156 km/h)
    for (uint32_t k = 0; k < 8; k++) {
        const double t = (boxes[k].first - ox) * odx + (boxes[k].second - oz) * odz + 40;
        std::vector<P> line = {{ox + odx * t, oz + odz * t}};
        if (t < 0) line.push_back(walk[0]);
        for (size_t i = 1; i < walk.size(); i++) line.push_back(walk[i]);
        std::vector<P> q = {line[0]};
        double left = PIT_AUTO, ux = odx, uz = odz;
        size_t i = 1;
        for (; i < line.size(); i++) {
            const double sx = line[i].first - q.back().first, sz = line[i].second - q.back().second;
            const double sl = std::sqrt(sx * sx + sz * sz);
            if (sl <= 0) continue;
            ux = sx / sl; uz = sz / sl;
            if (sl >= left) break;
            left -= sl;
            q.push_back(line[i]);
        }
        if (i == line.size()) left = 0;   // the walk ends first: the hand-back there
        const P end = {q.back().first + ux * left, q.back().second + uz * left};
        if (left > 0) q.push_back(end);
        q.push_back({end.first + ux * 16, end.second + uz * 16});
        std::vector<P> fine = {q[0]};   // no segment longer than 16 (as the walk's)
        for (size_t j = 1; j < q.size(); j++) {
            const double sx = q[j].first - q[j - 1].first, sz = q[j].second - q[j - 1].second;
            const int n = int(std::ceil(std::sqrt(sx * sx + sz * sz) / 16 - 1e-9));
            for (int m = 1; m < n; m++) fine.push_back({q[j - 1].first + sx * m / n, q[j - 1].second + sz * m / n});
            fine.push_back(q[j]);
        }
        q = fine;
        for (P& p : q) p = {double(float(p.first)), double(float(p.second))};
        hermite(q, out.exit[k]);
    }
    // Daytona's local paths into and out of a box (BEGINNER's three of each) turned to the lane: z by its
    // direction, x by that and by which side of it the boxes are (BEGINNER's: right of +z)
    // the room beside the boxes across the lane (on its wider side, up to 13 units, to a wall or no
    // ground): BEGINNER's moves into and out of a box swing the car up to 6.6 units across, which on
    // BEGINNER NIGHT's 8.5-wide lane (6.5 beside its boxes) put it into the walls; there they are
    // narrowed by room / 13 (BN 0.5; the other courses' lanes are wider: 1)
    double room = 13;
    for (const P& b : boxes) {
        double best = 0;
        for (const double sd : {-1.0, 1.0}) {
            double r = 0;
            while (r < 13 && inside(ground, b.first - odz * sd * (r + 0.5), b.second + odx * sd * (r + 0.5))) r += 0.5;
            best = std::max(best, r);
        }
        room = std::min(room, best);
    }
    const double sz = out.side;
    const double sx = (-out.side * (boxes[0].first - lane.back().first) < 0 ? sz : -sz) * room / 13;   // in doubles, as the tool
    const uint32_t tabs[2] = {PIT_INTO, PIT_OUTOF};
    for (int t = 0; t < 2; t++) {
        const uint32_t lst = PE_RAM_ROM + u32(pe, PE_RAM_ROM + tabs[t] + 4);
        for (int k = 0; k < 3; k++) {
            const uint32_t p = PE_RAM_ROM + u32(pe, lst + 4 * k);
            for (uint32_t i = 0; i < 16; i++) {
                const uint32_t q = p + 24 * i, fl = u32(pe, q + 20);
                putf(out.local[t][k], float(f32(pe, q) * sx)); putf(out.local[t][k], float(f32(pe, q + 4) * sz));
                putf(out.local[t][k], float(f32(pe, q + 8) * sx)); putf(out.local[t][k], float(f32(pe, q + 12) * sz));
                putf(out.local[t][k], f32(pe, q + 16)); put32(out.local[t][k], fl);
                if (fl >> 31) break;
            }
        }
    }
    return true;
}

bool make(const std::vector<uint8_t>& pe, const std::vector<uint8_t>& scud, int course, Graft& out, std::string& err,
          Options opt) {
    if (pe.size() != 0x800000 || scud.size() != 0x800000) { err = "scud graft: a program ROM is not 8 MB"; return false; }
    if (course < 0 || course > 4) { err = "scud graft: no such course"; return false; }
    const auto& s = scud;
    std::vector<uint8_t> d = pe;   // worked on in a copy; the changed ranges are the graft
    const auto se = entry(s, SCUD_DIR, course);
    std::set<uint32_t> starts = {0xFFC2BBA0, 0xFFD00000};
    for (int k = 0; k < 5; k++) for (uint32_t a : entry(s, SCUD_DIR, k)) starts.insert(a);
    auto size = [&](uint32_t a) { return *starts.upper_bound(a) - a; };
    const uint32_t nq = (se[9] - se[8]) / 0x40;
    const uint32_t dn = u32(d, u32(d, PE_DIR + 0x40 + 40));   // BEGINNER's section count (e10), read before its tables are reused
    uint8_t out_map[16] = {};

    // free room: the two runs, then BEGINNER's own tables (replaced), runs merged
    struct Run { uint32_t at, n; };
    std::vector<Run> free = {{FREE[0][0], FREE[0][1]}, {FREE[1][0], FREE[1][1]}};
    std::set<uint32_t> dstarts;
    for (int k = 0; k < 4; k++) for (uint32_t a : entry(d, PE_DIR, k)) dstarts.insert(a);
    const auto de = entry(d, PE_DIR, 1);
    for (uint32_t a : std::set<uint32_t>(de.begin(), de.end())) {
        const uint32_t n = *dstarts.upper_bound(a) - a;
        if (free.size() > 2 && free.back().at + free.back().n == a) free.back().n += n;
        else free.push_back({a, n});
    }
    std::vector<std::pair<uint32_t, uint32_t>> used;   // (address, length) written
    bool room = true;
    auto place = [&](const std::vector<uint8_t>& blob) -> uint32_t {
        const uint32_t n = (uint32_t(blob.size()) + 15) & ~15u;
        std::vector<size_t> order(free.size());
        for (size_t i = 0; i < order.size(); i++) order[i] = i;
        std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return free[a].n < free[b].n; });   // best fit
        for (size_t i : order) {
            Run& f = free[i];
            const uint32_t at = (f.at + 15) & ~15u;
            if (f.n >= n + (at - f.at)) {
                memcpy(d.data() + (at - BASE), blob.data(), blob.size());
                used.push_back({at, uint32_t(blob.size())});
                f.n -= n + (at - f.at);
                f.at = at + n;
                return at;
            }
        }
        if (room) err = "scud graft: no room for a table of " + std::to_string(blob.size()) + " bytes";
        room = false;
        return 0;
    };
    auto blob = [&](uint32_t a, uint32_t n) { return std::vector<uint8_t>(s.begin() + (a - BASE), s.begin() + (a - BASE) + n); };

    uint32_t now[14] = {};
    const uint32_t sn = u32(s, se[10]);   // Scud's section count
    for (int i : {0, 2, 4, 9, 10, 11, 12}) {
        uint32_t n = i == 9 ? nq * 0x30 : size(se[i]);
        if (n > 0x40000) n = i == 12 ? size(se[13]) - 0x20 : 0x8000;   // the last course's last tables: no next address
        auto t = blob(se[i], n);
        if (i == 11 && !opt.sections && sn > dn) {
            // e11: a row per segment (car +0x112), one bit per camera section (the sections that see a car
            // there: 0x54B9C), rows (count / 32 + 1) words wide. With the sections scaled (e10) Daytona
            // reads rows of its own width: each row made again, a bit set where any Scud section scaled
            // onto it had one (else the rows are read askew and the cars blink: TECHNICAL 15)
            const uint32_t sw = (sn >> 5) + 1, dw = (dn >> 5) + 1, rows = n / (4 * sw);
            std::vector<uint8_t> r(rows * dw * 4, 0);
            for (uint32_t row = 0; row < rows; row++)
                for (uint32_t v = 0; v < sn; v++) {
                    const uint8_t* w = &t[4 * (row * sw + (v >> 5))];   // bit v & 31 from the low end
                    if (w[3 - ((v & 31) >> 3)] >> (v & 7) & 1) {
                        const uint32_t nv = v * dn / sn, at = 4 * (row * dw + (nv >> 5)) + 3 - ((nv & 31) >> 3);
                        r[at] |= uint8_t(1u << (nv & 7));
                    }
                }
            t = r;
        }
        if (i == 10 && !opt.sections) {   // a section per quad; Daytona's per-section tables hold its count only
            if (sn > dn) {
                for (size_t j = 4; j + 1 < t.size(); j += 2) {
                    uint32_t v = uint32_t(t[j] << 8 | t[j + 1]);
                    if (v != 0xFFFF) { v = v * dn / sn; t[j] = uint8_t(v >> 8); t[j + 1] = uint8_t(v); }
                }
                set32(t, 0, dn);
            }
        }
        now[i] = place(t);
    }
    now[3] = place(blob(se[3], 4));
    // e1: Scud's four AI lines (pointer, count), used twice for Daytona's eight
    uint32_t pp[4], pn[4];
    for (int i = 0; i < 4; i++) { pp[i] = u32(s, se[1] + 8 * i); pn[i] = u32(s, se[1] + 8 * i + 4); }
    auto ptsb = blob(pp[0], (pp[1] - pp[0]) * 4);
    {
        static const double lat = getenv("M3_AI_LAT") ? atof(getenv("M3_AI_LAT")) : AI_LAT;          // debug (tuning): 0 keeps Scud's speeds
        static const double coast = getenv("M3_AI_COAST") ? atof(getenv("M3_AI_COAST")) : AI_COAST;
        if (lat > 0) for (int i = 0; i < 4; i++) fit_ai_speeds(ptsb, pp[i] - pp[0], pn[i], lat, coast);
        const double scale = ai_pace(course).target;
        if (scale != 1.0) for (int i = 0; i < 4; i++) scale_ai_speeds(ptsb, pp[i] - pp[0], pn[i], scale);
    }
    const uint32_t pts = place(ptsb);
    std::vector<uint8_t> lines;
    for (int r = 0; r < 2; r++) for (int i = 0; i < 4; i++) { put32(lines, pts + (pp[i] - pp[0])); put32(lines, pn[i]); }
    now[1] = place(lines);
    // e13: eight pointers to tables right after them
    auto e13 = blob(se[13], size(se[13]));
    const uint32_t e13_at = place(e13);
    for (int i = 0; i < 8; i++) set32(e13, 4 * i, e13_at + u32(s, se[13] + 4 * i) - se[13]);
    if (e13_at) memcpy(d.data() + (e13_at - BASE), e13.data(), e13.size());
    now[13] = e13_at;
    // the pit: Daytona's own on Scud's lane and boxes; none where Scud has none
    Pit pit;
    const bool has_pit = !opt.pit && pit_tables(pe, s, se, course, nq, pit);
    // e8: the quads, Daytona's attribute from Scud's kind; the pit lane's floor does not slow a car
    auto q = blob(se[8], nq * 0x40);
    for (uint32_t i = 0; i < nq; i++) {
        q[i * 0x40 + 0x3C] = has_pit && pit.floor[i] ? 0x8A : kind_attr(s[se[6] - BASE + i]);
        // low byte 0x04, | 1 on a triangle (corner 3 = corner 2): Daytona's walk 0x34FF4 skips the
        // third edge's test only then; without it the road lookup fails there (TECHNICAL 15)
        q[i * 0x40 + 0x3D] = memcmp(&q[i * 0x40 + 16], &q[i * 0x40 + 24], 8) == 0 ? 0x05 : 0x04;
    }
    {   // a wall's faces, as Daytona marks them: the low byte's bit 0x10 << i set when edge i (corner i to
        // i + 1) borders no polygon that is not a wall. The car body's wall test (0x33504) takes a wall
        // triangle's face from them; with none it took edge 3 to 0, a spoke of the fans where Scud's walls
        // bend, square to the road: running past one was a head-on crash (TECHNICAL 15, bug 11)
        using Edge = std::pair<uint64_t, uint64_t>;
        auto corner = [&](uint32_t i, int k) { uint64_t v; memcpy(&v, &q[i * 0x40 + 8 * (k & 3)], 8); return v; };
        auto edge = [&](uint32_t i, int k) { const uint64_t a = corner(i, k), b = corner(i, k + 1); return a < b ? Edge{a, b} : Edge{b, a}; };
        std::set<Edge> open;
        for (uint32_t i = 0; i < nq; i++)
            if (q[i * 0x40 + 0x3C] != 0x95)
                for (int k = 0; k < 4; k++) if (corner(i, k) != corner(i, k + 1)) open.insert(edge(i, k));
        for (uint32_t i = 0; i < nq; i++)
            if (q[i * 0x40 + 0x3C] == 0x95)
                for (int k = 0; k < 4; k++)
                    if (corner(i, k) == corner(i, k + 1) || !open.count(edge(i, k))) q[i * 0x40 + 0x3D] |= uint8_t(0x10 << k);
    }
    now[8] = place(q);
    // e5 / e7 in Daytona's form, 128 x 128
    std::map<uint32_t, std::vector<uint16_t>> cells;
    for (uint32_t cell = 0; cell < 128 * 128; cell++) {
        const uint16_t v = u16(s, se[5] + 2 * cell);
        if (!v) continue;
        const uint32_t a = se[7] + 4 * v, cnt = u32(s, a);
        auto& qs = cells[cell];
        for (uint32_t i = 0; i < cnt; i++) qs.push_back(uint16_t(u32(s, a + 4 + 4 * i)));
    }
    std::vector<Corners> corner(nq);
    for (uint32_t i = 0; i < nq; i++)
        for (int k = 0; k < 4; k++) { corner[i].x[k] = f32(s, se[8] + i * 0x40 + 8 * k); corner[i].z[k] = f32(s, se[8] + i * 0x40 + 8 * k + 4); }
    {   // the HUD map fitted to Scud's road (Scud's map model is drawn in its place: scene.cpp)
        float x0 = 1e30f, x1 = -1e30f, z0 = 1e30f, z1 = -1e30f;
        for (const Corners& c : corner)
            for (int k = 0; k < 4; k++) {
                x0 = std::min(x0, c.x[k]); x1 = std::max(x1, c.x[k]);
                z0 = std::min(z0, c.z[k]); z1 = std::max(z1, c.z[k]);
            }
        const float diag = std::sqrt((x1 - x0) * (x1 - x0) + (z1 - z0) * (z1 - z0));
        std::vector<uint8_t> m;
        putf(m, diag > 1 ? MAP_SPAN / diag : 1.0f); putf(m, (x0 + x1) / 2); putf(m, 0.0f); putf(m, (z0 + z1) / 2);
        memcpy(out_map, m.data(), 16);
    }
    for (auto& [cell, qs] : cells)
        for (uint16_t qn : qs) if (qn >= nq) { err = "scud graft: a cell list names a quad past the course's"; return false; }
    complete_cells(cells, corner);
    std::vector<uint8_t> g, l;
    if (!build(cells, corner, 128, 7, g, l, err)) return false;
    now[5] = place(g);
    now[7] = place(l);
    now[6] = now[7];   // Daytona's e6 is empty (== e7)
    // the time: Scud's start and checkpoint time (a normal race's list, by
    // difficulty) and its checkpoints, in BEGINNER's record (PE_REC)
    uint32_t ext[4] = {}, rec_at[2] = {};
    {
        auto sram = [&](uint32_t a) { return u32(s, SCUD_RAM_ROM + a); };
        const uint32_t srec = SCUD_REC + 0x80 * uint32_t(course), row = sram(sram(srec + 8)), cp = sram(srec + 12);
        const uint32_t count = sram(cp);
        std::vector<uint8_t> pairs, checks;
        for (int j = 0; j < 4; j++) {
            const uint32_t list = sram(row + 4 * j), start = sram(list);
            ext[j] = sram(list + 4);
            // Daytona's per-lap time: its own sum gives about ext at 8 laps (exact: Hook::frame)
            put32(pairs, start);
            put32(pairs, ext[j] * count + (start - ext[j] + 7) / 8);
        }
        for (uint32_t k = 0; k < count; k++) put32(checks, sram(cp + 4 * k));
        rec_at[0] = place(pairs);
        rec_at[1] = place(checks);
    }
    // the pit's tables
    uint32_t pit_at[6] = {}, exits[8] = {};
    if (has_pit) {
        pit_at[0] = place(pit.zone); pit_at[1] = place(pit.path); pit_at[2] = place(pit.boxes);
        for (uint32_t k = 0; k < 8; k++) exits[k] = place(pit.exit[k]);
        pit_at[3] = exits[0];
        for (int t = 0; t < 2; t++) {   // the local paths, each once, then each list of three pointers
            std::vector<uint8_t> lst;
            uint32_t at[3] = {};
            for (int k = 0; k < 3; k++) {
                int same = -1;
                for (int j = 0; j < k; j++) if (pit.local[t][j] == pit.local[t][k]) { same = j; break; }
                at[k] = same >= 0 ? at[same] : place(pit.local[t][k]);
                put32(lst, at[k]);
            }
            pit_at[4 + t] = place(lst);
        }
    }
    if (!room) return false;

    // cells where two quads overlap in (x, z) more than 3 units apart in height:
    // the road over itself (only MEDIUM's bridge on Scud's five courses)
    std::vector<Graft::Level> levels;
    {
        auto cy = [&](uint16_t n) { return f32(s, se[8] + n * 0x40 + 0x34); };
        auto overlap = [&](const Corners& a, const Corners& b) {   // separating axes of two convex quads
            for (const Corners* p : {&a, &b})
                for (int k = 0; k < 4; k++) {
                    const int k1 = (k + 1) & 3;
                    const float nx = p->z[k1] - p->z[k], nz = p->x[k] - p->x[k1];
                    if (nx == 0 && nz == 0) continue;
                    float a0 = 1e30f, a1 = -1e30f, b0 = 1e30f, b1 = -1e30f;
                    for (int j = 0; j < 4; j++) {
                        const float va = nx * a.x[j] + nz * a.z[j], vb = nx * b.x[j] + nz * b.z[j];
                        a0 = std::min(a0, va); a1 = std::max(a1, va); b0 = std::min(b0, vb); b1 = std::max(b1, vb);
                    }
                    if (a1 <= b0 + 1e-3f || b1 <= a0 + 1e-3f) return false;
                }
            return true;
        };
        for (auto& [cell, qs] : cells) {
            float hi = 1e30f, lo = -1e30f;   // the lowest upper quad, the highest lower one
            for (size_t i = 0; i < qs.size(); i++)
                for (size_t j = i + 1; j < qs.size(); j++) {
                    const float yi = cy(qs[i]), yj = cy(qs[j]);
                    if (std::fabs(yi - yj) <= 3 || !overlap(corner[qs[i]], corner[qs[j]])) continue;
                    hi = std::min(hi, std::max(yi, yj)); lo = std::max(lo, std::min(yi, yj));
                }
            if (hi > 1e29f) continue;
            Graft::Level lv;
            lv.off = now[7] - BASE + 8 * (uint32_t(g[2 * cell]) << 8 | g[2 * cell + 1]);
            lv.x = float(cell & 127) * 16 - 1024 + 8; lv.z = float(cell >> 7) * 16 - 1024 + 8;
            lv.mid = (hi + lo) / 2;
            for (int up = 0; up < 2; up++) {
                std::map<uint32_t, std::vector<uint16_t>> one{{cell, qs}};
                std::stable_sort(one[cell].begin(), one[cell].end(), [&](uint16_t a, uint16_t b) { return up ? cy(a) > cy(b) : cy(a) < cy(b); });
                std::vector<uint8_t> g1, l1;
                if (!build(one, corner, 128, 7, g1, l1, err)) return false;
                (up ? lv.high : lv.low).assign(l1.begin() + 32, l1.end());
            }
            levels.push_back(std::move(lv));
        }
    }

    out = Graft{};
    memcpy(out.exits, exits, sizeof exits);
    if (has_pit) { out.lane = pit.lane; out.lane_ground = pit.ground; out.lane_walls = pit.walls; }
    if (has_pit && lane_print()) {
        size_t n = 0; for (uint8_t v : pit.ground) n += v;
        size_t fl = 0; for (uint8_t v : pit.floor) fl += v;
        printf("lane: %zu quads its floor, %zu ground quads of %zu, %zu walls;", fl, n, pit.ground.size(), pit.walls.size());
        for (const auto& p : pit.lane) printf(" (%.1f, %.1f)", p.first, p.second);
        printf("\n");
    }
    out.levels = std::move(levels);
    out.course = course;
    memcpy(out.map, out_map, 16);
    out.signs = signs::read(s, course, se[8], nq);
    for (auto& [a, n] : used) out.rom.push_back({a - BASE, std::vector<uint8_t>(d.begin() + (a - BASE), d.begin() + (a - BASE) + n)});
    std::vector<uint8_t> dir;
    for (int i = 0; i < 14; i++) put32(dir, now[i]);
    out.rom.push_back({PE_DIR - BASE + 0x40, dir});
    std::vector<uint8_t> rec;
    put32(rec, rec_at[0]); put32(rec, rec_at[1]);
    out.rom.push_back({PE_REC - BASE + 8, rec});
    memcpy(out.rec, rec.data(), 8);
    memcpy(out.ext, ext, sizeof ext);
    // BEGINNER's pit pointers (ROM and the program's boot copy in RAM)
    auto both = [&](uint32_t ram, const std::vector<uint8_t>& bytes) {
        out.rom.push_back({PE_RAM_ROM + ram - BASE, bytes});
        out.ram.push_back({ram, bytes});
    };
    out.pit = has_pit;
    if (has_pit) {
        std::vector<uint8_t> v;
        put32(v, pit_at[0]); both(PIT_RAM + 4, v);
        v.clear(); put32(v, pit_at[1]); both(PIT_PATHS + 4, v);
        v.clear(); put32(v, pit_at[2]); both(PIT_BOXES + 4, v);
        both(PIT_BOXES_LINKED + 4, v);
        v.clear(); put32(v, pit_at[3]); both(PIT_EXITS + 4, v);
        both(PIT_EXITS_B + 4, v);
        v.clear(); put32(v, pit_at[4]); both(PIT_INTO + 4, v);
        v.clear(); put32(v, pit_at[5]); both(PIT_OUTOF + 4, v);
        both(PIT_SIDE + 2, {uint8_t(uint16_t(pit.side) >> 8), uint8_t(pit.side)});
    } else if (!opt.pit) {   // no pit: BEGINNER's pit-entry zone would send the car in; course 0's dummy instead
        const uint32_t o = PIT_ZONES - BASE;
        both(PIT_RAM + 4, std::vector<uint8_t>(d.begin() + o, d.begin() + o + 4));
    }
    return true;
}

void write(const Graft& g, std::vector<uint8_t>& crom) {
    for (auto& [o, b] : g.rom) memcpy(crom.data() + o, b.data(), b.size());
}

void apply(Model3& b, const Graft& g, Applied& a) {
    if (a.on) undo(b, a);
    a.rom.clear();
    for (auto& [o, bytes] : g.rom) {
        a.rom.push_back({o, std::vector<uint8_t>(b.crom.begin() + o, b.crom.begin() + o + bytes.size())});
        memcpy(b.crom.data() + o, bytes.data(), bytes.size());
    }
    // the program's RAM copies (made at boot) of what the graft changes there: the pit's pointers
    a.ram.clear();
    for (auto& [at, bytes] : g.ram) {
        a.ram.push_back({at, std::vector<uint8_t>(b.ram.begin() + at, b.ram.begin() + at + bytes.size())});
        memcpy(b.ram.data() + at, bytes.data(), bytes.size());
    }
    memcpy(a.map, b.ram.data() + MAP_RAM, 16);
    memcpy(b.ram.data() + MAP_RAM, g.map, 16);
    memcpy(a.rec, b.ram.data() + PE_REC_RAM + 8, 8);   // BEGINNER's time pairs and checkpoints (the boot copy)
    memcpy(b.ram.data() + PE_REC_RAM + 8, g.rec, 8);
    a.level.assign(g.levels.size(), -1);
    a.on = true;
    // the course's own race tune (Scud's music list, TECHNICAL 14) in place of
    // BEGINNER's (Daytona's music 06), the Z80 board started now (1.5 s) so it is up by the race
    static const int tune[5] = {3, 1, 2, 5, 4};   // BD, MEDIUM, BN, EXPERT, SB
    D2Board& d2 = d2_board(b);
    if (d2.race_music.present() && g.course >= 0 && g.course < 5) {
        b.dsb.swap_start = 0x5177B0;
        b.dsb.swap_select = SELECT_STREAM;   // the selects' stream (0A), already playing: the front end's Scud tune carries on over it
        b.dsb.swap_recheck();
        d2.race_tune = tune[g.course];
        d2.race_music.play_track(0);
        d2.race_tune_on = 0;
    }
}

void levels(Model3& b, const Graft& g, Applied& a) {
    if (!a.on || g.levels.empty()) return;
    auto f = [&](uint32_t at) { const uint8_t* p = b.ram.data() + at; uint32_t v = uint32_t(p[0]) << 24 | p[1] << 16 | p[2] << 8 | p[3]; float r; memcpy(&r, &v, 4); return r; };
    constexpr uint32_t CARS = 0x501080, CAR = 0x1000, NCARS = 40;   // PE's car blocks (TECHNICAL 15)
    constexpr float R2 = 48.0f * 48.0f;
    for (size_t i = 0; i < g.levels.size(); i++) {
        const Graft::Level& lv = g.levels[i];
        float best = R2, y = 0; bool any = false;
        for (uint32_t c = 0; c < NCARS; c++) {
            const uint32_t at = CARS + c * CAR;
            if (!b.ram[at] && !b.ram[at + 1] && !b.ram[at + 2] && !b.ram[at + 3]) continue;   // no car
            const float dx = f(at + 0x1C) - lv.x, dz = f(at + 0x24) - lv.z, d = dx * dx + dz * dz;
            if (d < best) { best = d; y = f(at + 0x20); any = true; }
            if (c == 0 && any) break;   // the player's car decides where it is
        }
        if (!any) continue;
        const int8_t want = y > lv.mid ? 1 : 0;
        if (a.level[i] == want) continue;
        const auto& bytes = want ? lv.high : lv.low;
        memcpy(b.crom.data() + lv.off, bytes.data(), bytes.size());
        a.level[i] = want;
    }
}

// the staff roll's keys as they were (staff_heights)
static void staff_undo(Model3& b, Applied& a) {
    for (auto it = a.staff.rbegin(); it != a.staff.rend(); ++it) memcpy(b.ram.data() + it->first, it->second.data(), it->second.size());   // last first
    a.staff.clear();
}

void undo(Model3& b, Applied& a) {
    if (!a.on) return;
    staff_undo(b, a);
    for (auto it = a.rom.rbegin(); it != a.rom.rend(); ++it)   // last first: right even where patches overlap
        memcpy(b.crom.data() + it->first, it->second.data(), it->second.size());
    for (auto it = a.ram.rbegin(); it != a.ram.rend(); ++it) memcpy(b.ram.data() + it->first, it->second.data(), it->second.size());
    a.ram.clear();
    memcpy(b.ram.data() + MAP_RAM, a.map, 16);
    memcpy(b.ram.data() + PE_REC_RAM + 8, a.rec, 8);
    a.rom.clear();
    for (auto it = a.rules.rbegin(); it != a.rules.rend(); ++it) memcpy(b.ram.data() + it->first, it->second.data(), it->second.size());
    if (!a.rules.empty() && b.cpu.native) b.cpu.native->code_written(NEAR_EFFECT_BRANCH, 4);   // code, put back too
    a.rules.clear();
    a.on = false;
    b.dsb.swap_start = b.dsb.swap_select = 0;   // a stream already swapped plays on there until it stops
    d2_board(b).race_tune = 0;
}

// the race rules in program RAM while a Scud course is in BEGINNER's slot
// (TECHNICAL 15 "Laps and the start"): BEGINNER's laps (the byte the race start
// takes in a normal race), and for a standing start ADVANCED's start entry
// (no rolling start) and Scud's standing grid over BEGINNER's records
static void rules(Model3& b, const Hook& h, Applied& a) {
    const int c = h.graft.course;
    if (c < 0 || c > 4) return;
    const bool stand = !h.rolling && (c == 1 || c == 3);   // Scud's MEDIUM and EXPERT stand still
    auto set = [&](uint32_t at, const uint8_t* v, size_t n) {
        bool kept = false;
        for (auto& [k, old] : a.rules) kept |= k == at;
        if (!kept) a.rules.push_back({at, std::vector<uint8_t>(b.ram.begin() + at, b.ram.begin() + at + n)});
        memmove(b.ram.data() + at, v, n);
    };
    // BEGINNER's own effect on the cars near the player (0x470D4, for course 1 only) looks the car's
    // segment up in a table of one-byte limits that ends at 200: on a longer road (MEDIUM: 534) the
    // walk runs off through memory and the game hangs (TECHNICAL 15 "Run-off slows the car"). Its
    // "course 1?" branch taken out: it returns, as on Daytona's other courses
    static const uint8_t NOP[4] = {0x60, 0, 0, 0};
    if (memcmp(b.ram.data() + NEAR_EFFECT_BRANCH, NOP, 4) != 0) {
        set(NEAR_EFFECT_BRANCH, NOP, 4);
        if (b.cpu.native) b.cpu.native->code_written(NEAR_EFFECT_BRANCH, 4);
    }
    const uint8_t laps = uint8_t(std::clamp(h.laps[c], 1, 99));
    set(RACE_LAPS + 1, &laps, 1);
    // a setting changed back to rolling: BEGINNER's own entry and grid again
    auto own = [&](uint32_t at) -> const uint8_t* {
        for (auto& [k, old] : a.rules) if (k == at) return old.data();
        return b.ram.data() + at;
    };
    set(START_KIND + 8, stand ? b.ram.data() + START_KIND + 16 : own(START_KIND + 8), 8);
    // the grid: BEGINNER's own records (a rolling start 114 segments back) or
    // Scud's standing grid, as Scud places it (MEDIUM, its RAM read at the
    // start): the player 5 segments behind the line, a car a segment to the
    // line, then one every two segments, on AI lines 0 and 3 in turn (Scud's
    // two lines there). Each record's other bytes (the car, its pace) kept.
    const uint32_t grid = uint32_t(b.ram[START_GRID + 4]) << 24 | b.ram[START_GRID + 5] << 16 | b.ram[START_GRID + 6] << 8 | b.ram[START_GRID + 7];
    if (grid + 40 * 8 > b.ram.size()) return;
    uint8_t recs[40 * 8];
    memcpy(recs, own(grid), sizeof recs);
    if (stand)
        for (int k = 0; k < 40; k++) {
            recs[8 * k + 1] = (k & 1) ? 3 : 0;
            recs[8 * k + 3] = uint8_t(int8_t(k < 6 ? k - 5 : 2 * (k - 5)));
        }
    else if (c == 3)
        // EXPERT rolling: Daytona's rolling-start driving cannot take the bend
        // into the Bull Ring (segments ~372-388 of 432; every car hit its wall
        // before the green, TECHNICAL 15 "AI cars at EXPERT's last corner"),
        // so the grid is on the straight after it: two abreast on lines 0 and
        // 3, a row every 2 segments, the front row 4 segments from the line,
        // the player (record 0) last at 42
        for (int k = 0; k < 40; k++) {
            recs[8 * k + 1] = (k & 1) ? 3 : 0;
            recs[8 * k + 3] = uint8_t(int8_t(-(4 + 2 * ((39 - k) / 2))));
        }
    const AiPace pace = ai_pace(c);
    const double top = pace.top;
    if (top != 1.0)
        for (int k = 0; k < 40; k++) {
            uint8_t* r = recs + 8 * k + 4;
            uint32_t u = uint32_t(r[0]) << 24 | r[1] << 16 | r[2] << 8 | r[3]; float f; memcpy(&f, &u, 4);
            f = float(f * top); memcpy(&u, &f, 4);
            r[0] = uint8_t(u >> 24); r[1] = uint8_t(u >> 16); r[2] = uint8_t(u >> 8); r[3] = uint8_t(u);
        }
    set(grid, recs, sizeof recs);
    // the AI cars' acceleration gain (read at 0x2e038, 0x731f4: car +0x3c = (grip x
    // drive terms - +0x16c) x this), TECHNICAL 15 "MEDIUM's AI cars slow"
    const double gain = pace.gain;
    if (gain != 1.0) {
        const uint8_t* o = own(AI_ACCEL_GAIN);
        uint32_t u = uint32_t(o[0]) << 24 | o[1] << 16 | o[2] << 8 | o[3]; float f; memcpy(&f, &u, 4);
        f = float(f * gain); memcpy(&u, &f, 4);
        const uint8_t v[4] = {uint8_t(u >> 24), uint8_t(u >> 16), uint8_t(u >> 8), uint8_t(u)};
        set(AI_ACCEL_GAIN, v, 4);
    }
    // the staff roll after a top-three finish (TECHNICAL 15 "The win animation on a Scud course"):
    // MEDIUM's shots and cuts in BEGINNER's place, the shots' first segments scaled to this road
    set(STAFF_SHOTS + 4, own(STAFF_SHOTS + 8), 4);
    set(STAFF_CUTS + 4, own(STAFF_CUTS + 8), 4);
    set(STAFF_COUNT + 1, own(STAFF_COUNT + 2), 1);
    for (const auto& [k, keys] : STAFF_SWAPS) {
        const uint8_t v[4] = {uint8_t(keys >> 24), uint8_t(keys >> 16), uint8_t(keys >> 8), uint8_t(keys)};
        set(STAFF_CUT_LIST + 4 * k, v, 4);
    }
    const uint32_t segs = uint32_t(b.ram[SEGMENTS]) << 24 | b.ram[SEGMENTS + 1] << 16 | b.ram[SEGMENTS + 2] << 8 | b.ram[SEGMENTS + 3];
    if (b.ram[COURSE_NOW] == 1 && segs > 0 && segs < 2000)
        for (uint32_t k = 0; k < STAFF_SHOT_N; k++) {
            const uint32_t at = STAFF_SHOT_LIST + 4 * k;
            const uint8_t* o = own(at);
            const uint32_t from = uint32_t(o[0] << 8 | o[1]) * segs / STAFF_SEGMENTS;
            const uint8_t v[2] = {uint8_t(from >> 8), uint8_t(from)};
            set(at, v, 2);
        }
}

// The staff roll's cameras kept over the road. A key (0x14 bytes: time, sample, angle, type, x, y, z)
// places the camera from the car's recorded place, its y over the road *there* (0xB7A80): on Scud's
// slopes a camera 10-26 units along is then under the road. Once the race is over (the samples are
// known) each key is raised by what the road between needs; nothing changes on a flat road.
static void staff_heights(Model3& b, Applied& a, int course) {
    auto u32 = [&](uint32_t at) -> uint32_t {
        const uint8_t* p = at + 4 <= b.ram.size() ? &b.ram[at] : at >= BASE && at - BASE + 4 <= b.crom.size() ? &b.crom[at - BASE] : nullptr;
        return p ? uint32_t(p[0]) << 24 | p[1] << 16 | p[2] << 8 | p[3] : 0;
    };
    auto f32 = [&](uint32_t at) { const uint32_t v = u32(at); float f; memcpy(&f, &v, 4); return f; };
    auto u16 = [&](uint32_t at) { return u32(at) >> 16; };
    // the road: a quad a segment (0x105FE0: 0x40 bytes, corners x, y, z: 0 and 1 across its start, 3
    // and 2 across its end)
    const uint32_t quads = u32(0x105FE0);
    const int count = int(u32(SEGMENTS));
    if (count < 8 || count > 2000 || !quads) return;
    auto corner = [&](int q, int c, int i) { return f32(quads + uint32_t(q) * 0x40 + uint32_t(c) * 12 + uint32_t(i) * 4); };
    auto nearest = [&](float x, float z, int from, int n) {
        int best = from; float bd = 1e30f;
        for (int k = 0; k < n; k++) {
            const int i = ((from + k) % count + count) % count;
            float mx = 0, mz = 0;
            for (int c = 0; c < 4; c++) { mx += corner(i, c, 0) / 4; mz += corner(i, c, 2) / 4; }
            const float d = (mx - x) * (mx - x) + (mz - z) * (mz - z);
            if (d < bd) { bd = d; best = i; }
        }
        return best;
    };
    // the road's height at (x, z), at its edge outside it; `in`: how to move to be 1 unit inside the edges
    auto height = [&](float x, float z, int q, float in[2]) {
        auto from_end = [&](int c0, int c1) {
            const float ax = corner(q, c0, 0), az = corner(q, c0, 2), ex = corner(q, c1, 0) - ax, ez = corner(q, c1, 2) - az;
            return std::fabs(ex * (z - az) - ez * (x - ax)) / std::max(0.001f, std::hypot(ex, ez));
        };
        const float d0 = from_end(0, 1), d1 = from_end(3, 2), t = d0 / std::max(0.001f, d0 + d1);
        float l[3], w[3];
        for (int i = 0; i < 3; i++) {
            l[i] = corner(q, 0, i) + (corner(q, 3, i) - corner(q, 0, i)) * t;
            w[i] = corner(q, 1, i) + (corner(q, 2, i) - corner(q, 1, i)) * t - l[i];
        }
        const float width = std::max(0.001f, std::hypot(w[0], w[2])), u = ((x - l[0]) * w[0] + (z - l[2]) * w[2]) / (width * width);
        const float edge = std::min(0.5f, 1.0f / width), v = std::clamp(u, edge, 1 - edge);
        if (in) { in[0] = (v - u) * w[0]; in[1] = (v - u) * w[2]; }
        return l[1] + w[1] * std::clamp(u, 0.0f, 1.0f);
    };
    struct Place { float x, y, z, road, ox, oz; };   // the camera, the road's height there; the offset that keeps it 1 unit inside the road
    uint8_t* r = b.ram.data() + 0x380000;
    static const bool print = getenv("M3_PRINT_STAFF") != nullptr;   // debug: what is changed here
    // a shot the race had no lap left for (a fast car is past its segment while the shot before it is
    // still recorded; one not finished at the flag is not listed either) shows nothing, its block 0xFF:
    // another's recording in its place, long enough, the furthest from it in the film. The program
    // empties the list before the next race (0xB6EA8)
    int taped[STAFF_SHOT_N];   // whose recording a shot shows
    {
        auto blocks = [&](int s) { return int(b.ram[STAFF_SHOT_LIST + 4 * uint32_t(s) + 2]); };
        const auto listed = [&](int s) { return r[0x24 + s] < 28; };
        for (int s = 0; s < int(STAFF_SHOT_N); s++) {
            taped[s] = s;
            if (listed(s)) continue;
            for (int k = 0; k < int(STAFF_SHOT_N); k++)
                if (listed(k) && blocks(k) >= blocks(s) && (taped[s] == s || std::abs(k - s) > std::abs(taped[s] - s))) taped[s] = k;
            if (print) printf("staff roll: shot %d not recorded, %s %d\n", s, taped[s] == s ? "none to stand in for" : "in its place", taped[s]);
        }
        for (int s = 0; s < int(STAFF_SHOT_N); s++) if (taped[s] != s) r[0x24 + s] = r[0x24 + taped[s]];
    }
    // a shot's road: from 40 segments before its first (the first shot starts at the line) to a third of the lap on (MEDIUM's road passes over itself: the level of the shot)
    int from = 0;
    const int span = count / 3 + 40;
    auto sample = [&](uint32_t block, uint32_t s) {   // sample s of the shot whose first block is `block`: 16 bytes a car (x, z, heading)
        for (uint32_t n = s / 57; n && block < 28; n--) block = r[4 + block];
        return 0x3800B4 + (std::min(block, 27u) * 57 + s % 57) * 0x288;
    };
    // the camera of a key of type `ty` for offset (ox, oy, oz) from sample s of the shot whose first block
    // is `block`: types 1 and 2 in the car's axes (its +z is behind it), 3 along the road (+z ahead)
    auto place = [&](uint8_t ty, uint32_t block, uint32_t s, float ox, float oy, float oz) {
        if (ty == 3) { ox = -ox; oz = -oz; }
        const uint32_t at = sample(block, s);
        const float cx = f32(at), cz = f32(at + 4), h = float(u16(at + 8)) * 6.2831853f / 65536.0f;
        const float x = cx + ox * std::cos(h) + oz * std::sin(h), z = cz + oz * std::cos(h) - ox * std::sin(h);
        const int i = nearest(cx, cz, from, span);
        float in[2];
        const float road = height(x, z, nearest(x, z, i - 30, 61), in), wx = x + in[0] - cx, wz = z + in[1] - cz;
        return Place{x, height(cx, cz, i, nullptr) + oy, z, road, wx * std::cos(h) - wz * std::sin(h), wx * std::sin(h) + wz * std::cos(h)};   // (near the car along the line: never the other level of a crossing)
    };
    // the rivals near a cut's camera: where it is in the car's axes, by the film's shot and car
    struct Near { int shot, car; uint32_t at; float x, z; };
    std::vector<Near> near;
    const bool toys = b.ram[COURSE_NOW] == 1 && course == 4;
    const float wide = toys ? 1.9f : 1.25f, along_car = toys ? 5.2f : 3.0f, tall = toys ? 3.5f : 1.6f;   // a car (SUPER BEGINNER's toys: the bus) and a little room
    int shot = 0, left = b.ram[STAFF_SHOT_LIST + 3];
    for (uint32_t c = 0; c < STAFF_CUT_N; c++) {
        while (left == 0 && ++shot < int(STAFF_SHOT_N)) left = b.ram[STAFF_SHOT_LIST + 4 * shot + 3];
        left--;
        from = int(u16(STAFF_SHOT_LIST + 4 * taped[shot])) - 40;
        const uint32_t block = r[0x24 + shot], keys = u32(STAFF_CUT_LIST + 4 * c);
        if (block >= 28) continue;   // not recorded
        auto type = [&](int k) { return b.ram[keys + 0x14 * k + 6]; };
        auto time = [&](int k) { return u16(keys + 0x14 * k); };
        auto off = [&](int k, int i) { return f32(keys + 0x14 * k + 8 + 4 * i); };
        auto put = [&](uint32_t at, uint32_t v) {
            a.staff.push_back({at, std::vector<uint8_t>(b.ram.begin() + at, b.ram.begin() + at + 4)});
            for (int i = 0; i < 4; i++) b.ram[at + i] = uint8_t(v >> (24 - 8 * i));
        };
        auto putf = [&](uint32_t at, float f) { uint32_t v; memcpy(&v, &f, 4); put(at, v); };
        for (int k = 1; k < 32 && time(k) != 0x160B; k++)
            if (type(k) == 5 && type(k - 1) == 3) {   // coasting straight on while the car leaves: back along the road instead
                const uint32_t at = keys + 0x14 * k;
                put(at, 227u << 16 | 227u);
                put(at + 4, (u32(at + 4) & 0xFFFF00FFu) | 3u << 8);
                putf(at + 16, off(k, 2) - 20);
            }
        for (int k = 0; k < 32 && time(k) != 0x160B; k++)
            if (type(k) == 2) {   // a standing camera: not in the barrier
                const Place p = place(type(k), block, u16(keys + 0x14 * k + 2), off(k, 0), off(k, 1), off(k, 2));
                if (std::hypot(p.ox - off(k, 0), p.oz - off(k, 2)) < 0.05f) continue;
                putf(keys + 0x14 * k + 8, p.ox);
                putf(keys + 0x14 * k + 16, p.oz);
            }
        // a camera far ahead of or behind the car, going with it: in a bend it leaves the road (BEGINNER
        // NIGHT: through a wall). Moved across, by as little as keeps it inside, eased from end to end
        for (int k = 0, e = 0; k + 1 < 32 && time(k) != 0x160B; k = std::max(e, k + 1)) {
            for (e = k; e + 1 < 32 && time(e + 1) != 0x160B && type(e + 1) == type(k); e++) {}
            if ((type(k) != 1 && type(k) != 3) || e == k || std::hypot(off(k, 0), off(k, 2)) < 4) continue;
            constexpr int STEPS = 24, MOVES = 33;   // moves of -4 .. 4
            static float out[STEPS + 1][MOVES];
            const float t0 = float(time(k)), t1 = float(time(e));
            float worst = 0;
            for (int i = 0; i <= STEPS; i++) {
                const float t = t0 + (t1 - t0) * float(i) / STEPS;
                int j = k;
                while (j + 1 < e && float(time(j + 1)) <= t) j++;
                const float f = std::clamp((t - float(time(j))) / std::max(1.0f, float(time(j + 1)) - float(time(j))), 0.0f, 1.0f);
                auto mix = [&](int n) { return off(j, n) + (off(j + 1, n) - off(j, n)) * f; };
                for (int m = 0; m < MOVES; m++) {
                    const float ox = mix(0) + float(m - MOVES / 2) * 0.25f, oz = mix(2);
                    const Place q = place(type(k), block, uint32_t(t), ox, 0, oz);
                    const float sx = type(k) == 3 ? -ox : ox, sz = type(k) == 3 ? -oz : oz;
                    out[i][m] = std::hypot(q.ox - sx, q.oz - sz);
                }
                worst = std::max(worst, out[i][MOVES / 2]);
            }
            if (worst < 1) continue;   // `place` asks for 1 unit inside: less than that is still on the road
            int b0 = MOVES / 2, b1 = MOVES / 2; float best = 1e30f;
            for (int m0 = 0; m0 < MOVES; m0++)
                for (int m1 = 0; m1 < MOVES; m1++) {
                    float cost = 0.02f * float(std::abs(m0 - MOVES / 2) + std::abs(m1 - MOVES / 2));
                    for (int i = 0; i <= STEPS; i++) cost += out[i][m0 + (m1 - m0) * i / STEPS];
                    if (cost < best) { best = cost; b0 = m0; b1 = m1; }
                }
            for (int j = k; j <= e; j++) {
                const float f = (float(time(j)) - t0) / std::max(1.0f, t1 - t0);
                putf(keys + 0x14 * j + 8, off(j, 0) + 0.25f * (float(b0 - MOVES / 2) + float(b1 - b0) * f));
            }
            if (print) printf("staff roll: cut %u keys %d-%d %.1f outside, across %.2f .. %.2f\n", c, k, e, worst - 1, 0.25f * float(b0 - MOVES / 2), 0.25f * float(b1 - MOVES / 2));
        }
        float up[32] = {};
        for (int k = 0; k + 1 < 32 && time(k) != 0x160B && time(k + 1) != 0x160B; k++) {
            const uint8_t t0 = type(k), t1 = type(k + 1);
            if (t0 < 1 || t0 > 3 || t1 < 1 || t1 > 3) continue;
            const bool along = t0 == t1 && t0 != 2;   // the offsets eased, the car going on; else from place to place
            const Place p = place(type(k), block, u16(keys + 0x14 * k + 2), off(k, 0), off(k, 1), off(k, 2));
            const Place q = place(type(k + 1), block, u16(keys + 0x14 * (k + 1) + 2), off(k + 1, 0), off(k + 1, 1), off(k + 1, 2));
            if (time(k + 1) <= time(k) + 1) {   // a change of camera, nothing between
                up[k] = std::max(up[k], p.road + std::min(0.5f, off(k, 1)) - p.y);
                up[k + 1] = std::max(up[k + 1], q.road + std::min(0.5f, off(k + 1, 1)) - q.y);
                continue;
            }
            float need = 0;
            constexpr int STEPS = 16;
            for (int i = 0; i <= STEPS; i++) {
                const float t = float(i) / STEPS;
                auto mix = [&](float m, float n) { return m + (n - m) * t; };
                Place at;
                if (along) at = place(t0, block, uint32_t(mix(float(time(k)), float(time(k + 1)))), mix(off(k, 0), off(k + 1, 0)), mix(off(k, 1), off(k + 1, 1)), mix(off(k, 2), off(k + 1, 2)));
                else {
                    at = {mix(p.x, q.x), mix(p.y, q.y), mix(p.z, q.z), 0, 0, 0};
                    at.road = height(at.x, at.z, nearest(at.x, at.z, from - 10, span + 20), nullptr);
                }
                need = std::max(need, at.road + std::min(0.5f, mix(off(k, 1), off(k + 1, 1))) - at.y);
            }
            up[k] = std::max(up[k], need); up[k + 1] = std::max(up[k + 1], need);
        }
        for (int k = 0; k < 32 && time(k) != 0x160B; k++) {
            if (up[k] < 0.05f) continue;
            const uint32_t at = keys + 0x14 * k + 12;
            const float y = f32(at) + up[k];
            putf(at, y);
            if (print) printf("staff roll: cut %u key %d up %.2f\n", c, k, up[k]);
        }
        for (int k = 0; k + 1 < 32 && time(k) != 0x160B && time(k + 1) != 0x160B; k++) {
            const uint8_t t0 = type(k), t1 = type(k + 1);
            if (t0 < 1 || t0 > 3 || t1 < 1 || t1 > 3) continue;
            const Place p = place(t0, block, u16(keys + 0x14 * k + 2), off(k, 0), off(k, 1), off(k, 2));
            const Place q = place(t1, block, u16(keys + 0x14 * (k + 1) + 2), off(k + 1, 0), off(k + 1, 1), off(k + 1, 2));
            for (uint32_t t = time(k); t < time(k + 1); t++) {
                const float f = float(t - time(k)) / float(time(k + 1) - time(k));
                auto mix = [&](float m, float n) { return m + (n - m) * f; };
                const float oy = mix(off(k, 1), off(k + 1, 1));
                if (oy > tall) continue;
                Place cam{mix(p.x, q.x), 0, mix(p.z, q.z), 0, 0, 0};
                if (t0 == t1 && t0 != 2) cam = place(t0, block, t, mix(off(k, 0), off(k + 1, 0)), oy, mix(off(k, 2), off(k + 1, 2)));
                const uint32_t at = sample(block, t);
                for (int n = 1; n < 40; n++) {
                    const uint32_t rec = at + 16 * uint32_t(n);
                    const float dx = cam.x - f32(rec), dz = cam.z - f32(rec + 4), h = float(u16(rec + 8)) * 6.2831853f / 65536.0f;
                    const float z = dx * std::sin(h) + dz * std::cos(h), x = dx * std::cos(h) - dz * std::sin(h);
                    if (std::fabs(z) < along_car && std::fabs(x) < 8) near.push_back({taped[shot], n, rec, x, z});
                }
            }
        }
    }
    // a rival that would drive through a camera goes past it instead: its places in that shot moved
    // across by the least that clears every cut's camera, towards the inside of the road if it can
    for (int sh = 0; sh < int(STAFF_SHOT_N); sh++)
        for (int n = 1; n < 40; n++) {
            auto clear = [&](float d) {
                for (const Near& v : near) if (v.shot == sh && v.car == n && std::fabs(v.x - d) < wide) return false;
                return true;
            };
            if (clear(0)) continue;
            from = int(u16(STAFF_SHOT_LIST + 4 * uint32_t(sh))) - 40;
            float best = 0, cost = 1e30f;
            for (int m = -24; m <= 24; m++) {
                const float d = float(m) * 0.25f;
                if (!clear(d)) continue;
                float outside = 0;
                for (const Near& v : near)
                    if (v.shot == sh && v.car == n) {
                        const float h = float(u16(v.at + 8)) * 6.2831853f / 65536.0f, x = f32(v.at) + d * std::cos(h), z = f32(v.at + 4) - d * std::sin(h);
                        float in[2];
                        height(x, z, nearest(x, z, from, span), in);
                        outside = std::max(outside, std::hypot(in[0], in[1]));
                    }
                const float now = std::fabs(d) + 4 * outside;
                if (now < cost) { cost = now; best = d; }
            }
            if (cost > 1e29f) { if (print) printf("staff roll: shot %d car %d: no way past\n", sh, n); continue; }
            const uint32_t blocks = b.ram[STAFF_SHOT_LIST + 4 * uint32_t(sh) + 2];
            for (uint32_t t = 0; t < blocks * 57; t++) {
                const uint32_t rec = sample(r[0x24 + sh], t) + 16 * uint32_t(n);
                const float h = float(u16(rec + 8)) * 6.2831853f / 65536.0f, x = f32(rec) + best * std::cos(h), z = f32(rec + 4) - best * std::sin(h);
                auto store = [&](uint32_t to, float f) { uint32_t v; memcpy(&v, &f, 4); for (int i = 0; i < 4; i++) b.ram[to + uint32_t(i)] = uint8_t(v >> (24 - 8 * i)); };
                store(rec, x); store(rec + 4, z);
            }
            if (print) printf("staff roll: shot %d car %d across %.2f\n", sh, n, best);
        }
}

// The race's recorder for the staff roll (0xB6F40, mode 0x11): it starts shot n when the car is in
// lap [0x380054] and past the shot's segment. For course 1 the program takes BEGINNER's seven shots
// out of order over three laps (0 2 3, 4 5 6, then 1); with MEDIUM's six they go in order here, and
// a shot a lap had no room for is taken in the next.
static void staff_recorder(Model3& b, Hook& h) {
    uint8_t* r = b.ram.data() + 0x380000;
    const uint8_t mode = b.ram[0x105005];
    if (mode != 0x11) {
        if (h.staff_taping && mode > 0x11) staff_heights(b, h.applied, h.graft.course);
        h.staff_taping = false; h.staff_shot = 0;
        return;
    }
    if (!h.staff_taping) staff_undo(b, h.applied);   // a new race: the last one's keys put back
    h.staff_taping = true;
    uint8_t& shot = r[0x5F];
    int lap = r[0x54] << 8 | r[0x55];
    if (h.staff_shot == 0 && shot == 2) shot = 1;
    else if (h.staff_shot == 3 && shot == 4) lap--;   // the program's next lap
    else if (h.staff_shot == int(STAFF_SHOT_N) - 1 && shot == 1) shot = 0;
    h.staff_shot = shot;
    const int now = int16_t(b.ram[0x501080 + 0x98] << 8 | b.ram[0x501080 + 0x99]);
    if (r[0x59] == 0 && now > lap) lap = now;   // not recording, and the lap it waits for is over
    r[0x54] = uint8_t(lap >> 8); r[0x55] = uint8_t(lap);
}

// An AI car's wheel after a scrape (TECHNICAL 15 "EXPERT's second crash place"). A wheel on a wall
// quad at a shallow angle (0x31B4C) starts a 31-frame reaction (car +0x8C), and while it runs the
// AI picks mode 4 (0x2CA40; +0x314), whose routine (0x2CA14, every frame) holds the wheel to 3 a
// frame (+0x338) for the mode's time (+0x316, 57 frames) and 57 more after it (+0x33A). Daytona's
// AI cuts its curves 2-4 units inside its line and Scud's roads have walls at their edges, so a
// car brushes one and runs on straight into the next bend. With the graft the hold is shortened;
// in the rolling start the program counts neither time (until the green), so it is counted here.
constexpr uint32_t AI_CARS = 0x501080, ROLLING = 0x1062CD;   // car 0 (the player), cars 0x1000 apart; 1 until the green
void scrape_hold(Model3& b) {
    static const int hold = getenv("M3_AI_HOLD") ? atoi(getenv("M3_AI_HOLD")) : 20;   // debug (tuning): frames of mode 4
    static const int tail = getenv("M3_AI_TAIL") ? atoi(getenv("M3_AI_TAIL")) : 10;   // debug (tuning): frames held after it
    if (hold < 0) return;   // debug: M3_AI_HOLD=-1, the program's own hold
    const bool rolling = b.ram[ROLLING] != 0;
    auto h16 = [](const uint8_t* p) { return int(int16_t(p[0] << 8 | p[1])); };
    auto s16 = [](uint8_t* p, int v) { p[0] = uint8_t(v >> 8); p[1] = uint8_t(v); };
    for (uint32_t k = 1; k < 40; k++) {
        uint8_t* c = b.ram.data() + AI_CARS + k * 0x1000;
        const bool mode4 = h16(c + 0x314) == 4;
        if (mode4) {
            int t = std::min(h16(c + 0x316), hold);
            if (rolling) { if (t <= 0) s16(c + 0x314, 0); else t--; }
            s16(c + 0x316, t);
        } else if (h16(c + 0x338) == 3) {
            int t = std::min(h16(c + 0x33A), tail);
            if (rolling) { if (t <= 0) s16(c + 0x338, 0x3FF); else t--; }   // 0x3FF: as the program gives it back (0x2C5FC)
            s16(c + 0x33A, t);
        }
    }
}

// The AI cars' damage on a Scud course (TECHNICAL 15 "AI cars smoking on EXPERT"). Each frame two
// cars touch, both gain (their relative speed x 12) & 7 in car +0x352 (0x30FCC, 0x31230); from 100
// the car's damage stage +0xC8 (0x42610: the table at 0xC9098 by model +5, bytes +0x58 / +0x59;
// 3 when car +0 bit 0x40) is 1 and its engine smokes. Scud's narrow streets keep Daytona's AI cars
// bunched and passing (mode 2 29% of the time, Daytona's EXPERT 11%), and they gather about four
// times the damage they do on Daytona's own courses: a car keeps AI_DAMAGE percent of what it takes
// (the player's own damage is left alone; linked races have no AI cars).
constexpr int AI_DAMAGE = 25;
constexpr uint32_t PLAYER_CAR = 0x737A7C, DAMAGE_STEPS = 0xC9098;
void keep_ai_damage(Model3& b, Hook& h) {
    static const int keep = getenv("M3_AI_DAMAGE") ? atoi(getenv("M3_AI_DAMAGE")) : AI_DAMAGE;   // debug (tuning): percent kept, 100 the program's own
    if (keep >= 100 || b.ram[LINKED]) return;
    auto r32 = [&](uint32_t a) { return uint32_t(b.ram[a]) << 24 | b.ram[a + 1] << 16 | b.ram[a + 2] << 8 | b.ram[a + 3]; };
    const uint32_t player = r32(PLAYER_CAR);
    for (uint32_t k = 1; k < 40; k++) {
        const uint32_t at = AI_CARS + k * 0x1000;
        if (at == player) continue;
        uint8_t* c = b.ram.data() + at;
        const uint16_t now = uint16_t(c[0x352] << 8 | c[0x353]);
        uint16_t& last = h.ai_damage[k];
        if (now <= last) { if (now < last) h.ai_damage_rest[k] = 0; last = now; continue; }   // none taken, or mended / a new race
        const uint32_t part = uint32_t(now - last) * uint32_t(keep) + h.ai_damage_rest[k];
        last = uint16_t(last + part / 100);
        h.ai_damage_rest[k] = uint16_t(part % 100);
        c[0x352] = uint8_t(last >> 8); c[0x353] = uint8_t(last);
        const uint8_t model = c[5];
        if (model < 8) continue;   // the program sets no stage for these (0x425C4)
        const uint32_t steps = r32(DAMAGE_STEPS + 4u * model);
        if (steps + 0x5A > b.ram.size()) continue;
        c[0xC8] = (c[3] & 0x40) ? 3 : last < b.ram[steps + 0x58] ? 0 : last < b.ram[steps + 0x59] ? 1 : 2;   // as 0x425D8..0x42610
    }
}

// The special's START actions (plan step 5b; Scud's numbers, TECHNICAL 15 "The
// specials' START actions" and "The specials in Daytona's terms"). Scud's
// courses are grafted unscaled, so its distances and speeds are taken as they are.
namespace {
constexpr int BOOSTS = 3, BOOST_FRAMES = 171, SHOT_FRAMES = 57;   // Scud's 3 a race, 0xAB, 57 (reload, shell life, repeat)
constexpr float BOOST_PUSH = 0.0025f;   // speed added a frame (Scud's push in km/h; 5a)
constexpr float BOOST_CAP = 1.62f;      // no push over this (350 km/h): a default to tune
constexpr float SHELL_SPEED = 2.41f, SHELL_FALL = 0.003f, SHELL_UP = 1.2f, SHELL_AHEAD = 0.5f;
constexpr float HIT_R2 = 4.0f, HIT_DY = 3.0f;   // Scud's radius^2 for most kinds; height: a guess (the shell falls)
// Scud's radius^2 by the hit car's kind (its table 0x7E910, read by 0x4EDC0; bug 17): the toys 8 tank
// 6.25, 9 bus 25, 0x0A rocket car 2.25, 0x0B cat 1 (0-3 the same four), the others 4
constexpr float HIT_R2_KIND[16] = {25, 1, 6.25f, 2.25f, 4, 4, 4, 4, 6.25f, 25, 2.25f, 1, 4, 4, 4, 4};
constexpr float HIT_SLOW = 0.5f;        // a hit car's speed cut: a guess to tune
constexpr uint32_t FLIP = 0x08000000;   // car +0: a hard wall hit, the flip clip (TECHNICAL 15 "Daytona's crash flip")
constexpr uint32_t SND_BOOST = 0xA01223, SND_FIRE = 0xA01226, SND_HIT = 0xA01227, SND_MEOW = 0xA01170, SND_HORN = 0xA01218;
float rd(const Model3& b, uint32_t a) { const uint32_t u = uint32_t(b.ram[a]) << 24 | b.ram[a + 1] << 16 | b.ram[a + 2] << 8 | b.ram[a + 3]; float f; memcpy(&f, &u, 4); return f; }
void wr(Model3& b, uint32_t a, float f) { uint32_t u; memcpy(&u, &f, 4); for (int i = 0; i < 4; i++) b.ram[a + i] = uint8_t(u >> (24 - 8 * i)); }
// a car's speed scaled: +0x34 and its velocity +0x78..+0x80 together (0x27150 takes the speed from the velocity)
void scale_speed(Model3& b, uint32_t car, float to) {
    const float v = rd(b, car + 0x34);
    if (v < 0.01f) return;
    wr(b, car + 0x34, to);
    for (uint32_t c = 0; c < 3; c++) wr(b, car + 0x78 + 4 * c, rd(b, car + 0x78 + 4 * c) * to / v);
}
}  // namespace

// The player's body on a steep fall (TECHNICAL 15 "The cars lift over Scud's bumps"). The program
// keeps the sprung body's point (car +0xC08) at most 0.5 over the road (0x27EF8..0x27F28; at rest
// about 0.46), but against car +0x20 as the frame before left it: the wheels write the new height
// after it (0x203E8). So the body floats by what the road falls in a frame: up to 0.1 on Daytona's
// courses, 0.4 on BEGINNER DAY's fall (segments 125-145). The same limit again, against the road the
// car is on now. The next frame starts the body from +0x74 (0x26C54), so that goes down with it.
void hold_body(Model3& b) {
    static const uint64_t from = getenv("M3_BODY_HOLD_FROM") ? strtoull(getenv("M3_BODY_HOLD_FROM"), nullptr, 0) : 0;   // debug: from that frame only (a huge one: never)
    if (b.frame < from) return;
    constexpr uint32_t BODY_LIMIT = 0xC0F80;   // 0.25: half the most the point may be over the road
    const float most = 2.f * rd(b, BODY_LIMIT);
    for (uint32_t k = 0; k < 40; k++) {
        const uint32_t car = AI_CARS + k * 0x1000;
        const uint8_t* c = b.ram.data() + car;
        if (!(c[2] & 0x10) || (c[1] & 0x01)) continue;   // +0: 0x1000 a sprung body (never an AI car), 0x10000 in the pit
        const float over = rd(b, car + 0xC08) - rd(b, car + 0x20) - most;
        if (!(over > 0.f)) continue;
        wr(b, car + 0xC08, rd(b, car + 0xC08) - over);
        wr(b, car + 0x74, rd(b, car + 0x74) - over);
    }
}

void Hook::specials(Model3& b) {
    const int kind = special_now(b);
    const uint8_t mode = b.ram[0x105005];
    if (kind < 0 || b.ram[LINKED] || mode < 0x0f) {   // not racing with a special (0x0e: the start's countdown)
        if (mode < 0x0e) sp = Specials{};             // a new race gets all three boosts again
        sp.held = false; sp.boost = 0; sp.shell.live = false;
        return;
    }
    static const bool print = getenv("M3_PRINT_SHELL") != nullptr;   // debug: the specials' actions each frame they act
    const bool held = !(b.inputs.in0 & 0x10), press = held && !sp.held;
    sp.held = held;
    const uint32_t player = uint32_t(b.ram[PLAYER_CAR]) << 24 | b.ram[PLAYER_CAR + 1] << 16 | b.ram[PLAYER_CAR + 2] << 8 | b.ram[PLAYER_CAR + 3];
    if (player < AI_CARS || player >= AI_CARS + 40 * 0x1000) return;
    if (kind == 3) {   // rocket
        if (press && sp.boost == 0 && sp.boosts > 0) {
            sp.boosts--; sp.boost = BOOST_FRAMES; sounds.push_back(SND_BOOST);
            if (print) fprintf(stderr, "special f%llu: boost, %d left\n", (unsigned long long)b.frame, sp.boosts);
        }
        if (sp.boost > 0) {
            sp.boost--;
            const float v = rd(b, player + 0x34);
            if (b.inputs.analog[1] >= 0x20 && v > 0.05f && v < BOOST_CAP) scale_speed(b, player, std::min(v + BOOST_PUSH, BOOST_CAP));
        }
    } else if (kind == 2) {   // tank
        if (sp.reload > 0) sp.reload--;
        if (press && !sp.shell.live && sp.reload == 0) {
            const float h = float(int16_t(b.ram[player + 0x48] << 8 | b.ram[player + 0x49])) * 6.2831853f / 65536.f;
            const float fx = -std::sin(h), fz = -std::cos(h);   // the car's forward (checked against its velocity)
            Shell& s = sp.shell;
            s.live = true; s.age = 0;
            s.p[0] = rd(b, player + 0x1C) + fx * SHELL_AHEAD; s.p[1] = rd(b, player + 0x20) + SHELL_UP; s.p[2] = rd(b, player + 0x24) + fz * SHELL_AHEAD;
            s.v[0] = rd(b, player + 0x78) + fx * SHELL_SPEED; s.v[1] = 0; s.v[2] = rd(b, player + 0x80) + fz * SHELL_SPEED;
            sp.reload = SHOT_FRAMES; sounds.push_back(SND_FIRE);
            if (print) fprintf(stderr, "special f%llu: shell from (%.1f, %.1f, %.1f) v (%.2f, %.2f)\n", (unsigned long long)b.frame, s.p[0], s.p[1], s.p[2], s.v[0], s.v[2]);
        }
        Shell& s = sp.shell;
        if (s.live) {
            for (int i = 0; i < 3; i++) s.p[i] += s.v[i];
            s.v[1] -= SHELL_FALL;
            if (++s.age >= SHOT_FRAMES) { s.live = false; if (print) fprintf(stderr, "special f%llu: shell gone\n", (unsigned long long)b.frame); }
            static float closest = 1e9f; static int closest_k = -1;   // debug print: the nearest pass of this shell
            if (s.age == 1) closest = 1e9f;
            for (uint32_t k = 0; k < 40 && s.live; k++) {
                const uint32_t c = AI_CARS + k * 0x1000;
                if (c == player || !(b.ram[c] | b.ram[c + 1] | b.ram[c + 2] | b.ram[c + 3])) continue;
                const float dx = rd(b, c + 0x1C) - s.p[0], dy = rd(b, c + 0x20) - s.p[1], dz = rd(b, c + 0x24) - s.p[2];
                if (print && dx * dx + dz * dz < closest) { closest = dx * dx + dz * dz; closest_k = int(k); }
                static const bool flat = getenv("M3_HIT_FLAT") != nullptr;   // debug: 4 for every kind (before bug 17)
                const float r2 = toy_kinds.empty() || flat ? HIT_R2 : HIT_R2_KIND[toy_kinds[k % toy_kinds.size()] & 15];
                if (dx * dx + dz * dz > r2 || std::fabs(dy) > HIT_DY) continue;
                s.live = false;
                b.ram[c] |= uint8_t(FLIP >> 24);   // the program's flip (over 150 km/h), its smoke and crash sound
                sp.hit_car = int(k); sp.hit_wait = 4;
                if (!toy_kinds.empty()) {   // by the toy it is drawn as (plan step 5g)
                    const uint8_t tk = toy_kinds[k % toy_kinds.size()];
                    const int slot = tk == 0x0A ? 0 : tk == 8 ? 1 : tk == 9 ? 2 : -1;
                    if (slot >= 0 && sp.hits[slot] < 99) sp.hits[slot]++;
                    if (print) fprintf(stderr, "special f%llu: car %u is toy kind %x: hits %u %u %u\n", (unsigned long long)b.frame, k, tk, sp.hits[0], sp.hits[1], sp.hits[2]);
                }
                sounds.push_back(SND_HIT);
                if (print) fprintf(stderr, "special f%llu: shell hit car %u at %.0f km/h, %.2f away\n", (unsigned long long)b.frame, k, rd(b, c + 0x34) * 216.f, std::sqrt(dx * dx + dz * dz));
            }
            if (print && s.live && b.frame % 10 == 0) fprintf(stderr, "special f%llu: shell at (%.1f, %.1f, %.1f), nearest pass so far %.1f (car %d)\n", (unsigned long long)b.frame, s.p[0], s.p[1], s.p[2], std::sqrt(closest), closest_k);
        }
        if (sp.hit_car >= 0 && --sp.hit_wait == 0) {   // after the flip has begun (it reads the km/h)
            const uint32_t c = AI_CARS + uint32_t(sp.hit_car) * 0x1000;
            scale_speed(b, c, rd(b, c + 0x34) * HIT_SLOW);
            sp.hit_car = -1;
        }
    } else {   // bus, cat: a sound at the press, again every 57 frames while held
        if (press) sp.repeat = 0;
        if (held && --sp.repeat <= 0) {
            sounds.push_back(kind == 0 ? SND_HORN : SND_MEOW);
            sp.repeat = SHOT_FRAMES;
            if (print) fprintf(stderr, "special f%llu: %s%s\n", (unsigned long long)b.frame, kind == 0 ? "horn" : "meow", press ? "" : " (held)");
        }
    }
}

// A car that crosses the line in the pit lane on the final lap (Daytona gives no pit then: its zone
// wants a lap before the last) is GOAL!, and the game's own AUTO DRIVE takes over: its aim (0x2C3E4)
// is the AI line's point ahead moved across by car +0x318 (along (-dz, dx) of the line's direction),
// and after the finish the game eases +0x318 to 0 at 0.2 a frame. On Daytona's courses that is
// harmless; on Scud's the lane runs walled beside the road, and the car was driven sideways through
// the lane's wall (bug 20; TECHNICAL 15 "Daytona's pit lane on the final lap"). So after the finish,
// once the player's car is on the lane's own ground (road polygon +0x1A0) with no wall between it and
// the lane's middle, +0x318 is set each frame to the lane's middle 12 units on (its distance across
// from the AI line point nearest to it) until the lane's end, where the lane meets the line; the
// game's easing then goes on from there. Elsewhere after the finish, while a wall by the lane lies
// between the car and its line and between it and the game's aim, +0x318 is held at the car's own
// distance across, so the car runs on along its own ground to an opening instead of scraping the wall (BEGINNER NIGHT's apron
// between the lane and the road; TECHNICAL 15 "After the finish beside BEGINNER NIGHT's pit").
void finish_in_lane(Model3& b, Hook& h) {
    const Graft& g = h.graft;
    const uint8_t mode = b.ram[0x105005];
    if (mode < 0x12 || g.lane.size() < 2) { h.lane_finish = h.wall_hold = false; return; }
    auto r32 = [&](uint32_t a) -> uint32_t {
        const uint8_t* p = a + 4 <= b.ram.size() ? &b.ram[a] : a >= 0xFF800000u && a - 0xFF800000u + 4 <= b.crom.size() ? &b.crom[a - 0xFF800000u] : nullptr;
        return p ? uint32_t(p[0]) << 24 | p[1] << 16 | p[2] << 8 | p[3] : 0;
    };
    auto rf = [&](uint32_t a) { const uint32_t v = r32(a); float f; memcpy(&f, &v, 4); return f; };
    const uint32_t car = r32(PLAYER_CAR);
    if (car < AI_CARS || car + 0x1000 > b.ram.size()) return;
    const float cx = rf(car + 0x1C), cy = rf(car + 0x20), cz = rf(car + 0x24);
    auto set_across = [&](float off) {
        uint32_t v; memcpy(&v, &off, 4);
        for (int i = 0; i < 4; i++) b.ram[car + 0x318 + i] = uint8_t(v >> (24 - 8 * i));
    };
    // a wall by the lane at (x, z), within 3 units of the car's height (not a road above or below)
    auto in_wall = [&](float x, float z) {
        for (const auto& w : g.lane_walls) {
            if (std::fabs(w[8] - cy) > 3.0f) continue;
            const float x0 = std::min(std::min(w[0], w[2]), std::min(w[4], w[6])), x1 = std::max(std::max(w[0], w[2]), std::max(w[4], w[6]));
            const float z0 = std::min(std::min(w[1], w[3]), std::min(w[5], w[7])), z1 = std::max(std::max(w[1], w[3]), std::max(w[5], w[7]));
            if (x < x0 || x > x1 || z < z0 || z > z1) continue;
            bool pos = false, neg = false;
            for (int k = 0; k < 4; k++) {
                const float ax = w[2 * k], az = w[2 * k + 1], bx = w[(2 * k + 2) & 7], bz = w[(2 * k + 3) & 7];
                if (ax == bx && az == bz) continue;
                const float v = (bx - ax) * (z - az) - (bz - az) * (x - ax);
                pos |= v > 0; neg |= v < 0;
            }
            if (!(pos && neg)) return true;
        }
        return false;
    };
    // the car's way from (ax, az) to (bx, bz): its middle and its sides, 1.5 units each way
    auto blocked = [&](float ax, float az, float bx, float bz) {
        const float l = std::sqrt((bx - ax) * (bx - ax) + (bz - az) * (bz - az));
        if (!(l > 0)) return in_wall(ax, az);
        const float nx = -(bz - az) / l * 1.5f, nz = (bx - ax) / l * 1.5f;
        const int n = int(l * 2) + 1;
        for (int j = 1; j <= n; j++)
            for (const float side : {0.f, 1.f, -1.f})
                if (in_wall(ax + (bx - ax) * j / n + nx * side, az + (bz - az) * j / n + nz * side)) return true;
        return false;
    };
    // the AI line (the car's: +0x118 its base, +0x116 its point): its point nearest (x, z) among the 60
    // from the car's on, and the line's direction there
    const uint32_t base = r32(car + 0x118), idx = (r32(car + 0x114) & 0xFFFF) / 0x1C, e1 = r32(0x105FAC);
    uint32_t count = 0;
    for (int l = 0; l < 8 && e1; l++) if (r32(e1 + 8 * l) == base) { count = r32(e1 + 8 * l + 4); break; }
    if (!count || count > 4096) return;
    struct Pt { float x, z, dx, dz; };
    auto line_at = [&](float x, float z, Pt& p) {
        uint32_t k = idx; float kd = 1e30f;
        for (uint32_t j = 0; j < 60; j++) {
            const uint32_t i = (idx + j) % count;
            const float dx = rf(base + 0x1C * i) - x, dz = rf(base + 0x1C * i + 8) - z, d = dx * dx + dz * dz;
            if (d < kd) { kd = d; k = i; }
        }
        const uint32_t n = (k + 1) % count;
        p.x = rf(base + 0x1C * k); p.z = rf(base + 0x1C * k + 8);
        p.dx = rf(base + 0x1C * n) - p.x; p.dz = rf(base + 0x1C * n + 8) - p.z;
        const float dl = std::sqrt(p.dx * p.dx + p.dz * p.dz);
        if (!(dl > 0)) return false;
        p.dx /= dl; p.dz /= dl;
        return true;
    };
    // where the car is along the lane: the nearest segment, and the distance along to there
    float best = 1e30f, run = 0, at = 0;
    for (size_t i = 0; i + 1 < g.lane.size(); i++) {
        const float ax = g.lane[i].first, az = g.lane[i].second, dx = g.lane[i + 1].first - ax, dz = g.lane[i + 1].second - az;
        const float l2 = dx * dx + dz * dz, l = std::sqrt(l2);
        const float t = l2 > 0 ? std::clamp(((cx - ax) * dx + (cz - az) * dz) / l2, 0.f, 1.f) : 0.f;
        const float ex = ax + dx * t - cx, ez = az + dz * t - cz, d = ex * ex + ez * ez;
        if (d < best) { best = d; at = run + t * l; }
        run += l;
    }
    const float along = at, lane_len = run;
    // the lane's middle 12 units on
    float lx = g.lane.back().first, lz = g.lane.back().second;
    {
        const float want = along + 12;
        float r = 0;
        for (size_t i = 0; i + 1 < g.lane.size(); i++) {
            const float ax = g.lane[i].first, az = g.lane[i].second, dx = g.lane[i + 1].first - ax, dz = g.lane[i + 1].second - az;
            const float l = std::sqrt(dx * dx + dz * dz);
            if (l > 0 && r + l >= want) { const float t = (want - r) / l; lx = ax + dx * t; lz = az + dz * t; break; }
            r += l;
        }
    }
    if (!h.lane_finish && along < lane_len - 1.0f) {
        const uint32_t poly = r32(car + 0x1A0);
        if (poly < g.lane_ground.size() && g.lane_ground[poly] && !blocked(cx, cz, lx, lz)) {
            h.lane_finish = true;
            if (lane_print())
                printf("lane finish: frame %llu car (%.1f, %.1f) poly %u, %.1f from the lane's middle\n", (unsigned long long)b.frame, cx, cz, poly, std::sqrt(best));
        }
    }
    if (h.lane_finish) {
        if (along >= lane_len - 1.0f) { h.lane_finish = false; return; }   // the lane's end: the line from here
        Pt p;
        if (line_at(lx, lz, p)) set_across((lx - p.x) * -p.dz + (lz - p.z) * p.dx);
        return;
    }
    // not in the lane: the game's aim, the line's point about 16 units on moved across by +0x318
    Pt p;
    if (!line_at(cx, cz, p)) return;
    Pt q = p;
    if (!line_at(p.x + p.dx * 16, p.z + p.dz * 16, q)) return;
    const float now = rf(car + 0x318);
    const float ax = q.x - q.dz * now, az = q.z + q.dx * now;
    // only a car with a wall between it and its line (by the pit, off the road): a car on the road
    // never, nor where the road passes over itself (MEDIUM's crossing: walls of the other level)
    const bool hold = blocked(cx, cz, p.x, p.z) && blocked(cx, cz, ax, az);
    if (hold) set_across((cx - q.x) * -q.dz + (cz - q.z) * q.dx);   // the car's own distance across: on parallel
    if (hold != h.wall_hold && lane_print())
        printf("wall hold %s: frame %llu car (%.1f, %.1f) across %.1f, line (%.1f, %.1f), aim (%.1f, %.1f)\n", hold ? "on" : "off", (unsigned long long)b.frame, cx, cz, now, p.x, p.z, ax, az);
    h.wall_hold = hold;
}

void Hook::frame(Model3& b, const std::function<bool(int, Graft&)>& make) {
    levels(b, graft, applied);
    if (applied.on) rules(b, *this, applied);
    if (applied.on && b.ram[COURSE_NOW] == 1) staff_recorder(b, *this);
    if (applied.on && b.ram[COURSE_NOW] == 1) scrape_hold(b);   // in a race on the grafted course
    if (applied.on && b.ram[COURSE_NOW] == 1) keep_ai_damage(b, *this);
    if (applied.on && b.ram[COURSE_NOW] == 1) hold_body(b);
    if (applied.on && graft.pit && b.ram[COURSE_NOW] == 1) {
        // the exit path of the box a car is leaving (phases 4 and 5, car +0xF4D; its box +0xF4C), the
        // player's car first: the program reads the course's pointer each frame of phase 5 (0x8CF20).
        // Written straight over the graft's own (undo puts BEGINNER's back). Two cars leaving different
        // boxes at once would share one (not met: no AI car pits; linked play not tried).
        int box = -1;
        for (uint32_t k = 0; k < 40 && box < 0; k++) {
            const uint8_t* c = b.ram.data() + AI_CARS + k * 0x1000;
            if ((c[1] & 1) && (c[0xF4D] == 4 || c[0xF4D] == 5) && c[0xF4C] < 8) box = c[0xF4C];   // car +0 bit 0x10000: in the pit
        }
        if (box >= 0)
            for (const uint32_t at : {PIT_EXITS + 4, PIT_EXITS_B + 4})
                for (int i = 0; i < 4; i++) b.ram[at + i] = uint8_t(graft.exits[box] >> (24 - 8 * i));
    }
    if (applied.on && graft.pit && b.ram[COURSE_NOW] == 1) finish_in_lane(b, *this);
    else lane_finish = wall_hold = false;
    if (applied.on && b.ram[COURSE_NOW] == 1) {
        // what a checkpoint adds: Scud's for the difficulty (as the race start picks its pair; linked: the second)
        const uint32_t v = graft.ext[b.ram[LINKED] ? 1 : b.ram[DIFFICULTY] & 3];
        for (int i = 0; i < 4; i++) b.ram[CHECK_ADD + i] = uint8_t(v >> (24 - 8 * i));
    }
    const uint8_t mode = b.ram[0x105005], sub = b.ram[0x105006];   // PE's game mode, its select submode (dome.h)
    at_select = mode == 0x0d && sub == 0x0a;
    // 0x105008: PE's select timer (32 bits, frames); at step 0x0c it first
    // counts the 90-frame wait, then the car select's own time (570) is loaded
    const uint32_t wait = uint32_t(b.ram[0x105008]) << 24 | b.ram[0x105009] << 16 | b.ram[0x10500a] << 8 | b.ram[0x10500b];
    if (hiding && !(mode == 0x0d && (sub == 0x0a || sub == 0x0b || (sub == 0x0c && wait < 0x100)))) hiding = false;
    if (!at_select) asking = passing = false;
    // the announcer calls the picked Scud course as Daytona's card of its
    // kind (MEDIUM, EXPERT; the BEGINNERs as BEGINNER) at the select's
    // decision (sent in step 0x0c's 90-frame wait, ~25 frames after the gas)
    d2_board(b).course_call = mode == 0x0d && (sub == 0x0a || sub == 0x0b || (sub == 0x0c && wait < 0x100)) ? (want == 1 ? 0x3C : want == 3 ? 0x3D : 0) : 0;
    if (mode < 0x0c) special = -1;
    if (mode == 0x0d && sub == 0x0c && b.ram[PE_SELECT_PHASE] == 3) {   // Daytona's car select, until the pick: START held (in0 bit 0x10 low) on SB picks a special
        static const int8_t by_card[4] = {0, 2, 1, 3};   // EASY bus, NORMAL tank, HARD cat, SPECIAL rocket
        const uint8_t card = b.ram[PE_CAR_CURSOR];
        special = racing() == 4 && !(b.inputs.in0 & 0x10) && card < 4 ? by_card[card] : -1;
    }
    specials(b);
    if (sounds.size() > 64) sounds.erase(sounds.begin(), sounds.end() - 64);   // nobody taking them
    static const bool print_special = getenv("M3_PRINT_SPECIAL") != nullptr;   // debug: the car select's cursor, START, the special
    if (print_special && mode == 0x0d && b.frame % 10 == 0)
        fprintf(stderr, "special f%llu: step %02x phase %d cursor %d start %d -> %d\n", (unsigned long long)b.frame, sub, b.ram[PE_SELECT_PHASE], b.ram[PE_CAR_CURSOR], !(b.inputs.in0 & 0x10), special);
    if (!ask) want = -1;   // our select off (the Courses row, linked play): Daytona's own; a race already on keeps its course to the attract
    if (mode < 0x0c) { undo(b, applied); return; }
    if (!at_select) return;
    if (ask && !passing) { asking = true; return; }   // the window's select first
    if (want < 0) { undo(b, applied); return; }
    if (applied.on && graft.course == want) return;
    if (graft.course != want) {
        undo(b, applied);   // made from Daytona's own ROM
        if (!make(want, graft)) { want = -1; graft = Graft{}; return; }
    }
    apply(b, graft, applied);
}

bool Hook::mirrored(const Model3& b) const {
    const uint8_t mode = b.ram[0x105005];
    return mirror && racing() >= 0 && mode >= 0x0e && mode <= 0x11;
}

bool Hook::special_asked(const Model3& b) const {
    return special >= 0 && b.ram[0x105005] == 0x0d && b.ram[0x105006] == 0x0c && b.ram[PE_SELECT_PHASE] == 3;
}

int Hook::special_now(const Model3& b) const {
    const uint8_t mode = b.ram[0x105005];
    return racing() == 4 && mode >= 0x0e && mode <= 0x11 ? special : -1;
}

bool Hook::staff_roll(const Model3& b) { return b.ram[0x105005] >= 0x15; }

bool Hook::race_shown(const Model3& b) {
    const uint8_t mode = b.ram[0x105005];
    return (mode == 0x0f && b.ram[0x105006] >= 6) || mode == 0x10 || mode == 0x11;
}

void Hook::lap_board(const Model3& b, int& done, int& laps) const {
    done = -1; laps = 0;
    const uint8_t mode = b.ram[0x105005];
    if (racing() < 0 || b.cfg.step < 0x20 || mode < 0x0e || mode > 0x11) { board_half_met = false; board_laps_was = 0xffff; return; }
    auto r32 = [&](uint32_t a) -> uint32_t {   // RAM or the program ROM (the graft's tables)
        const uint8_t* p = a + 4 <= b.ram.size() ? &b.ram[a] : a >= 0xFF800000u && a - 0xFF800000u + 4 <= b.crom.size() ? &b.crom[a - 0xFF800000u] : nullptr;
        return p ? uint32_t(p[0]) << 24 | p[1] << 16 | p[2] << 8 | p[3] : 0;
    };
    const uint32_t car = 0x501080;
    const uint16_t d = uint16_t(r32(car + 0x98) >> 16);   // car_lap (program_map): laps done, 0xFFFF in the rolling start
    laps = int(r32(0x105014) & 0xffff);                    // the race's laps (0x1af34 copies them to 0x105016)
    if (d == 0xffff) { done = 0; return; }
    // as Scud's 0x35FE4: one more once the car is past half the lap, so the
    // board ahead of the line tells the lap about to begin (FINAL LAP on the
    // way into the last, GOAL on the last); half by the player's AI line
    // point (+0x114 / 0x1C) against the line's count (e1, 0x105FAC)
    const uint32_t base = r32(car + 0x118), idx = (r32(car + 0x114) & 0xffff) / 0x1C, e1 = r32(0x105FAC);
    uint32_t count = 0;
    for (int l = 0; l < 8 && e1; l++) if (r32(e1 + l * 8) == base) { count = r32(e1 + l * 8 + 4); break; }
    if (d != board_laps_was) { board_laps_was = d; board_laps_at = b.frame; }
    const bool half = count && count < 4096 && idx * 2 >= count;
    if (count && !half) board_half_met = true;
    done = d + (half && board_half_met && b.frame > board_laps_at + 30 ? 1 : 0);
    static const bool print = getenv("M3_PRINT_BOARD") != nullptr;   // debug
    static int was = -2;
    if (print && done != was) { fprintf(stderr, "board: frame %llu laps done %d of %d\n", (unsigned long long)b.frame, done, laps); was = done; }
}

int Hook::special_drawn(const Model3& b) const {
    return racing() == 4 && b.ram[0x105005] >= 0x0e ? special : -1;   // reset below 0x0c (the attract) and at the course choice
}

uint32_t Hook::select_timer(const Model3& b) {
    return uint32_t(b.ram[0x105008]) << 24 | b.ram[0x105009] << 16 | b.ram[0x10500a] << 8 | b.ram[0x10500b];
}

void Hook::inputs(Model3& b) {
    // a mirrored race: the wheel turned round, so a turn to the right on
    // screen is one to the left in the (unchanged) world, as Scud's 0x230B0
    // does (before the test autopilot, which steers by the world)
    if (mirrored(b)) b.inputs.analog[0] = uint8_t(std::clamp(0x100 - int(b.inputs.analog[0]), 0, 255));
    if (asking) {   // our select over Daytona's: nobody at its cabinet (the wheel on BEGINNER)
        b.inputs.analog[0] = 0x80;
        b.inputs.analog[1] = b.inputs.analog[2] = 0;
        b.inputs.in0 |= 0x10;
        return;
    }
    if (!passing) return;
    // PE's select: the wheel's position is the course (0x80 BEGINNER), the
    // gas or the time running out decides (TECHNICAL 12; START does not);
    // the gas pulsed, 4 frames each, released first (the graft goes in after
    // the first frame, still on the select; a player's foot already down is
    // not a new press)
    b.inputs.analog[0] = 0x80;
    b.inputs.analog[1] = (pass_frames++ & 4) ? 0xff : 0;
    b.inputs.analog[2] = 0;
    b.inputs.in0 |= 0x10;
}

}  // namespace m3::scud_graft
