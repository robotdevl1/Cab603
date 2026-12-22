// Our course select over Daytona's running one (Scud Race's courses in
// Daytona 2, TECHNICAL 15): Scud's five cards (Canvas::pictures 5-9, by
// Scud's course index; 0-4 the photos) at the game's pixels; timed by
// Daytona's timer (courses_left); Ask::CourseChosen with `course` (Scud's
// index) when one is picked or the time runs out. A ui::GameScreen the
// menus show (FrontEnd::show_screen; core split step 5c3). Our code (MIT).
#pragma once
#include "core/ui/frontend.h"
#include "../cab_asks.h"
#include "../cab_settings.h"

namespace cab {

// Daytona's select timer (0x105008) as our select reads it: the address first
// holds the last screen's countdown (after a race 405, 404 .. then 0), then
// the select's own 570 is loaded and runs down. Only that one counts: the
// leftover taken for it ran out at once and picked by itself
struct SelectClock {
    static constexpr uint32_t FULL = 0x23A;   // 570 frames
    static constexpr uint32_t HOLD_AT = 24;   // the pick's graft and gas pulse take ~10 frames (TECHNICAL 15)
    bool fresh = true, loaded = false, running = false;
    uint32_t was = 0;
    void open() { *this = SelectClock{}; }
    // each board frame of the select; true once the select's own timer runs
    bool step(uint32_t t) {
        if (!fresh && t > HOLD_AT && t <= FULL && (t > was || t + 1 < was)) loaded = true;   // a jump: loaded anew
        if (!fresh && loaded && t + 1 == was) running = true;
        fresh = false;
        was = t;
        return running;
    }
};

class CourseSelect : public ui::GameScreen {
public:
    CourseSelect(const Options& o, Asks& a) : opt(o), asks(a) {}
    // opened over Daytona's select (then FrontEnd::show_screen(this)); seconds: the time given
    void open(float seconds = 20);
    ui::Request update(const ui::Input& in, float t_screen, float dt) override;
    void draw(ui::Canvas& c, bool pad_hints) override;

    // the time left on Daytona's own select timer under ours (the board runs
    // it; TECHNICAL 15 "Our course select in the window"): picked at 0
    void courses_left(float seconds) { course_time = t_screen + seconds; }
    // the cabinet's wheel alone (-1..1, controls.wheel_alone) each frame on
    // our select: once it has moved from where it rested, the course lit is
    // the wheel's place, as on Scud's own select (TECHNICAL 15 "Scud's course
    // select follows the wheel's position"); the keys' hint then goes
    void course_wheel(float w);
    // PE's select's intro, set each frame by the caller (cab::Module::frame_start's
    // select_anim): which of its card parts are up (headers, maps, the
    // panel's box) and how far its layers 2 and 3 move them (game pixels);
    // Scud's cards' headers and bodies follow, so they drop in as PE's
    struct SelectAnim { bool head = true, body = true, box = true; int hx = 0, bx = 0, by = 0; } select_anim;
    int course = 0;
    // Scud's "reverse" (a mirror, TECHNICAL 15): the caller sets course_start
    // each frame while the cabinet's START is held (and course_start_shown,
    // at once: the cards' maps drawn mirrored, as Scud's select does); a pick made with it held is mirrored (course_mirror)
    bool course_start = false, course_start_shown = false;
    bool course_mirror = false;
    // after CourseChosen the screen stays black (no input) until the caller
    // leaves it: Daytona's own select, passed under it, never seen
    bool course_held = false;
    // while held: the picked course's scenery pack being made (0..1; < 0 not
    // making, plain black); the select stays up (the board held under it), its
    // panel reading PREPARING; preparing_other: another course's pack, already
    // under way, is finished first
    float course_preparing = -1;
    bool preparing_other = false;

private:
    struct Hit { float x, y, w, h; int index; };
    const Options& opt;
    Asks& asks;
    // the place highlighted (in Scud's left-to-right order), the seconds
    // given; the wheel: where it rested, moved since, its last place
    int course_pos = 1;
    float course_time = 20;
    float t_screen = 0;
    // no pick by a press meant for the screen before (the name entry skipped, START
    // tapped again): not before the cards are up, nor until no press came for a moment
    static constexpr float QUIET_S = 0.4f;
    float quiet_left = QUIET_S;
    float wheel_rest = 0;
    bool wheel_seen = false, wheel_on = false;
    int wheel_pos = -1;
    bool picked = false;            // picked this frame: CourseChosen on the next (as the menus' closing fade of 0 s did)
    std::vector<Hit> hits;          // the cards, last frame (the mouse)
};

} // namespace cab
