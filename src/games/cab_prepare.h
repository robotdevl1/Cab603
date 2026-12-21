// Cab603's part of the PREPARE step (core split step 5b; TECHNICAL 18): the
// jobs it registers with the core's ui::Preparer (Battle on the Edge's dome,
// Scud Race's course pictures and its five scenery packs, the games' names
// on the rows) and the logo run's board (the hooks, LINK ID SINGLE after a
// new EEPROM's first boot). Our code (MIT).
#pragma once
#include "../core/ui/prepare.h"
#include <functional>
#include <string>

namespace m3 { class SceneryPacks; }

namespace cab {

// the tag add() takes for Scud's courses (the Courses option accepted)
inline const char* const SCUD_COURSES = "scud courses";

// the arcade looks of Cab603's sets (ui::set_arcade_look): first thing in
// main, before any board or Preparer
void register_arcade_looks();

// the board of a logo run (run_to_logo): Daytona's hooks, then LINK ID SINGLE
ui::LogoBoard logo_board();
// a game's name on the rows ("Daytona USA 2")
std::string game_title(const std::string& set);

struct PrepareHooks {
    std::function<bool(std::string& err)> dome_load;   // the dome's pack loaded from cache/ (false: not made)
    std::function<void()> dome_ready;                  // loaded: the renderer may use it
    std::function<void()> pictures_made;               // Scud's course pictures written (a job's thread)
};
// data_root: data/; packs: Scud's (made on their own makers, the rows shown)
void add_prepare_jobs(ui::Preparer& prep, const std::string& data_root, m3::SceneryPacks& packs, PrepareHooks hooks);

} // namespace cab
