// Our course select over Daytona's (see course_select.h); moved from the
// core's menus in core split step 5c3.
#include "course_select.h"
#include <algorithm>
#include <cmath>

namespace cab {

using namespace ui;

namespace {
// Scud Race's courses by its index (scud_graft, course_pictures) and the
// order its own select shows them in, left to right
const char* const SCUD_COURSE_NAMES[5] = {"BEGINNER DAY", "MEDIUM", "BEGINNER NIGHT", "EXPERT", "SUPER BEGINNER"};
const int SCUD_COURSE_ORDER[5] = {4, 0, 2, 1, 3};
}

void CourseSelect::open(float seconds) {
    t_screen = 0;
    hits.clear();
    picked = false;
    course_pos = 1;   // BEGINNER DAY (the maintainer, 2026-12-15): the wheel centred, the timeout's pick if nothing moves
    course = SCUD_COURSE_ORDER[course_pos];
    course_time = seconds;
    wheel_seen = wheel_on = false;
    wheel_pos = -1;
    course_held = false;
    course_start = course_start_shown = course_mirror = false;
    course_preparing = -1;
    preparing_other = false;
    quiet_left = QUIET_S;
}

// left / right along Scud's order, accept (or the time running out) picks;
// no way back (the cabinet's select has none)
Request CourseSelect::update(const Input& in, float t, float dt) {
    t_screen = t;
    if (picked) {   // picked last frame
        picked = false;
        course_held = true;
        asks.ask = Ask::CourseChosen;
        return Request::Game;
    }
    if (course_held) return Request::None;
    auto move_to = [&](int pos) {
        course_pos = std::clamp(pos, 0, 4);
        course = SCUD_COURSE_ORDER[course_pos];
    };
    auto pick = [&]() { course_mirror = course_start; picked = true; return Request::None; };
    int over = -1;
    for (const Hit& h : hits)
        if (in.mouse_x >= h.x && in.mouse_x < h.x + h.w && in.mouse_y >= h.y && in.mouse_y < h.y + h.h) over = h.index;
    if (in.mouse_moved && over >= 0) move_to(over);
    bool take = quiet_left <= 0;
    if (!take) {
        bool pressed = in.mouse_click;
        for (Nav n : in.nav) pressed |= n == Nav::Accept;
        if (pressed || !select_anim.box) quiet_left = QUIET_S;
        else quiet_left -= dt;
    }
    if (take && in.mouse_click && over >= 0) { move_to(over); return pick(); }
    for (Nav n : in.nav) {
        if (n == Nav::Left) move_to(course_pos - 1);
        else if (n == Nav::Right) move_to(course_pos + 1);
        else if (n == Nav::Accept && take) return pick();
    }
    if (t_screen >= course_time) return pick();
    return Request::None;
}

void CourseSelect::course_wheel(float w) {
    if (course_held || picked) return;
    if (!wheel_seen) { wheel_seen = true; wheel_rest = w; return; }
    if (!wheel_on && std::fabs(w - wheel_rest) > 0.04f) wheel_on = true;   // (a wheel held turned when the screen opened: left be until it moves)
    if (!wheel_on) return;
    // Daytona's own select's places on channel 0 (0x80 centred), measured
    // (TECHNICAL 15 "Our select steered as Daytona's"): centred BEGINNER DAY
    // (where the screen opens; the maintainer, 2026-12-15), then BN from
    // 0x8F, MEDIUM from 0xAC, EXPERT from 0xC8 (PE's three edges); SB on the
    // left, past PE's first step mirrored (0x70 and below). A little
    // hysteresis so a wheel on a border does not flicker
    const float ch = 128.0f + w * 127.0f;
    const float edge[4] = {0x70, 0x8E, 0xAB, 0xC7};
    int pos = 0;
    while (pos < 4 && ch > edge[pos]) pos++;
    if (wheel_pos >= 0 && pos != wheel_pos) {
        const float lo = wheel_pos > 0 ? edge[wheel_pos - 1] - 2 : -1e9f, hi = wheel_pos < 4 ? edge[wheel_pos] + 2 : 1e9f;
        if (ch > lo && ch <= hi) pos = wheel_pos;
    }
    if (pos != wheel_pos) {   // only when the wheel's place changes: the keys still step between
        wheel_pos = pos;
        course_pos = pos;
        course = SCUD_COURSE_ORDER[pos];
    }
}

// our course select over Daytona's own (local/plans/SCUD_SELECT_PLAN.md):
// drawn at the game's 496x384 pixels (Canvas::game_area, nearest), where the
// board's layer 2 (PE's cards, the panel's black box) and layer 0's lap
// badges are left out, so it reads as the tile layers: Scud's five cards in
// its own select's places, the red corner brackets of PE's lit card, the
// panel's box with two lines in the game's font (TECHNICAL 15 "Our course
// select in the window")
void CourseSelect::draw(Canvas& c, bool pad_hints) {
    static const char* const LENGTH[5] = {"SHORT", "MEDIUM", "SHORT", "LONG", "VERY SHORT"};   // by Scud's course index, as its cards read
    const Color AMBER = Color::hex(0xF0C000), WHITE = Color::hex(0xFFFFFF), GREY = Color::hex(0x8C8C8C),
                RED = Color::hex(0xEB0000), BLACK = Color(0, 0, 0, 1);
    const Canvas::GameArea& a = c.game_area;
    auto pic = [&](int i) -> const Image* {
        return size_t(i) < c.pictures.size() && c.pictures[size_t(i)].ok ? &c.pictures[size_t(i)] : nullptr;
    };
    // text in the game's 8x16 font at the game's pixels (one font pixel a game pixel)
    auto text = [&](float gx, float gy, const std::string& t, Color col, Align al = LEFT) {
        c.game_text_at(a.x + gx * a.k, a.y + gy * a.k, a.k, t, col, al);
    };
    // the five cards (88x184, Scud's places: x 8 + 98 k, y 72); the lit one
    // bright, the others dimmed; PE's red corner brackets round it, under it.
    // Through PE's intro they come as PE's do (select_anim): the header
    // (card rows 0-40) with PE's header plates (layer 2), the body (rows
    // 40-184) dropping out from under it with PE's maps (layer 3's scroll:
    // its fall, bounce and sideways shake), the panel's box last
    const float CW = 88, CH = 184, CY = 72, HEAD = 40;
    const SelectAnim& an = select_anim;
    const bool settled = an.head && an.body && an.box;   // (the box comes as the maps land: no flicker through their bounce)
    const bool decided = course_held && course_preparing < 0;   // Daytona's "course decided": every card dimmed, no bracket (as PE's)
    const bool mirrored = course_held ? course_mirror : course_start_shown;   // after the pick: as picked, START held or not
    hits.clear();
    if (settled && !decided) {
        const float x = 8 + 98 * float(course_pos) + float(an.bx), o = 5, t = 7, arm = 23;
        const float x0 = x - o, y0 = CY - o, x1 = x + CW + o, y1 = CY + CH + o;
        for (int corner = 0; corner < 4; corner++) {
            const float cx = corner & 1 ? x1 - arm : x0, cy = corner & 2 ? y1 - t : y0;   // the horizontal arm
            const float vx = corner & 1 ? x1 - t : x0, vy = corner & 2 ? y1 - arm : y0;   // the vertical one
            c.game_rect(cx, cy, arm, t, RED);
            c.game_rect(vx, vy, t, arm, RED);
        }
    }
    // the card's rows r0..r1 drawn at game y (a part; START held: the map band 40-168 mirrored)
    auto rows = [&](const Image& im, float x, float r0, float r1, float y, Color tint) {
        auto part = [&](float a0, float a1, bool flip) {
            const float p0 = std::max(r0, a0), p1 = std::min(r1, a1);
            if (p1 <= p0) return;
            c.game_image_part(im, x, y + (p0 - r0), CW, p1 - p0, flip ? 1.0f : 0.0f, p0 / CH, flip ? 0.0f : 1.0f, p1 / CH, tint);
        };
        if (!mirrored) part(0, CH, false);
        else { part(0, 40, false); part(40, 168, true); part(168, CH, false); }
    };
    for (int k = 0; k < 5; k++) {
        const int n = SCUD_COURSE_ORDER[k];
        const float x = 8 + 98 * float(k);
        const Color tint = (k == course_pos && !decided) || !settled ? WHITE : Color(0.55f, 0.55f, 0.55f, 1);
        if (const Image* im = pic(5 + n)) {
            if (an.body) {   // the body: moved by layer 3's scroll, never above the header's foot (it comes out from under it)
                const float y = CY + HEAD + float(an.by);
                const float cut = std::max(0.0f, CY + HEAD - y);   // rows of the body hidden under the header
                if (cut < CH - HEAD) rows(*im, x + float(an.bx), HEAD + cut, CH, y + cut, tint);
            }
            if (an.head) rows(*im, x + float(an.hx), 0, HEAD, CY, tint);
        } else if (an.head) {   // not made: a plain card with its place's number
            c.game_rect(x, CY, CW, CH, Color(0.2f, 0.2f, 0.2f, 1));
            text(x + CW * 0.5f, CY + CH * 0.5f - 8, std::to_string(k + 1), tint, CENTER);
        }
        hits.push_back(Hit{a.x + x * a.k, a.y + CY * a.k, CW * a.k, CH * a.k, k});
    }
    if (!an.box) return;
    // the panel's black box (layer 2's, left out) and its two lines
    c.game_rect(106, 318, 382, 51, BLACK);
    const int n = SCUD_COURSE_ORDER[course_pos];
    text(116, 322, std::string("SCUD RACE  ") + SCUD_COURSE_NAMES[n], AMBER);
    if (course_held && course_preparing >= 0) {   // the pick's scenery pack being made (once, from Scud's ROMs)
        const int pct = std::clamp(int(course_preparing * 100.0f), 0, 99);
        text(116, 344, std::string(preparing_other ? "ANOTHER COURSE FIRST " : "PREPARING THE COURSE ") + std::to_string(pct) + "%", WHITE);
        c.game_rect(116, 362, 362, 3, Color(0.25f, 0.2f, 0, 1));
        c.game_rect(116, 362, std::max(2.0f, 362 * std::clamp(course_preparing, 0.0f, 1.0f)), 3, AMBER);
        return;
    }
    const int laps = opt.scud.laps[std::clamp(n, 0, m3::ScudSettings::COURSES - 1)];
    text(116, 344, std::string(LENGTH[n]) + " COURSE x " + std::to_string(laps) + " LAPS", WHITE);
    if (mirrored) text(478, 322, "MIRROR", RED, RIGHT);
    // keys and pads: what moves and picks (a wheel's player has PE's caption)
    if (!wheel_on) text(478, 344, pad_hints ? "\u2190\u2192 A" : "\u2190\u2192 ENTER", GREY, RIGHT);
}

} // namespace cab
