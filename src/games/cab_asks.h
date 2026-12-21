// What Cab603's own rows, pages and screens asked of the program: the core's
// menus give one ui::Request::Game and the game keeps which it was (core split
// step 5c3; TECHNICAL 18). cab::Module::request takes it. Our code (MIT).
#pragma once

namespace cab {

enum class Ask {
    None,
    LinkHost,       // Link play: host a race (the lobby opens)
    LinkJoin,       // Link play: join Rows::join_address : join_port
    LinkStart,      // the linked race starts (the host's START, or the host's start reached a joiner)
    LinkLeave,      // out of the lobby
    CourseChosen,   // our course select (Scud's courses in Daytona 2): CourseSelect::course
    ScudAccept,     // the Courses pop-up's OK: Scud Race's courses on (set), to be prepared now
};

struct Asks {
    Ask ask = Ask::None;
    Ask take() { const Ask a = ask; ask = Ask::None; return a; }
};

} // namespace cab
