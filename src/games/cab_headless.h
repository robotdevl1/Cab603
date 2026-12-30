// Cab603 on the core's headless tool (core split step 6c; TECHNICAL 18): its
// app::HeadlessGame (cab::Module::headless()). Daytona's and Scud's steps of
// cab603_headless: the dome and Scud's courses drawn (--dome, --scenery,
// --scud-course with the graft, SB's bowling), the makers (--make-dome,
// --make-scenery, --course-pictures, --scud-graft), linked play (--link),
// the autopilot (--drive) and the game's debug switches. Our code (MIT).
#pragma once
#include "core/app/headless.h"
#include "../net/link.h"
#include "daytona/dome.h"
#include "daytona/race_extras.h"
#include "scud/scud_bowling.h"
#include "scud/scud_signs.h"
#include "scud/scud_graft.h"
#include <memory>
#include <string>
#include <vector>

namespace cab {

class Headless : public app::HeadlessGame {
public:
    std::string usage() const override;
    bool arg(const std::string& a, const std::function<std::string()>& next) override;
    int job(const std::string& out) override;
    bool before_power(m3::Model3&) override;
    bool start(m3::Model3&, m3::VkRenderer&, m3::Scene& scene, m3::Scene& prev) override;
    void inputs(m3::Model3&) override;
    void after_frame(m3::Model3&) override;
    void scene(m3::Model3&, m3::Scene&) override;
    void from_3d(m3::Model3&, m3::Scene&) override;
    void below(m3::Model3&, const m3::Scene&, uint32_t* px, int width) override;
    const uint32_t* overlay(m3::Model3&, int width) override;
    ui::LogoBoard logo_board() override;

private:
    m3::RaceState race_state;   // Daytona's additions to the scene walk, kept from picture to picture (race_extras.h)
    bool use_dome = false, make_dome = false, dome_outdoor = false;   // stage 9: BotE's dome in PE's BEGINNER; make its pack
    std::string course_pics;               // --course-pictures DIR: Scud's course pictures (ui::make_course_pictures)
    int make_scenery = -1, scenery = -1;   // stage 11 B: Scud course N's scenery (make the pack; draw it)
    bool scud_rolling = false;             // --scud-rolling: every Scud course starts rolling (the window's Scud start setting)
    long scud_off = -1;                    // --scud-course-off F: our select turned off from frame F (the Courses row off mid-session)
    uint64_t drive_from = 0;               // --drive F: our autopilot steers player 1 from frame F (0: off)
    uint64_t race_from = 0;                // --race F: the racing driver (racer.h) from frame F
    bool scud_mirror = false;              // --mirror: the --scud-course race mirrored (Scud's "reverse", START held at the pick)
    int scud_course = -1;                  // --scud-course N: Scud's course N grafted in at PE's course select (as the window does), its scenery drawn
    int graft_n = -1;                      // --scud-graft N FILE: PE's program ROM with Scud's course N, written (a check against scud_course.py)
    std::string graft_file;
    std::string link_to;                   // --link host|auto|ADDRESS (stage 10)
    int link_port = net::DEFAULT_PORT, link_count = 2;   // --link-port; --link-count: the host waits for that many cabinets
    net::NetLink link;

    m3::DomeChoice dome_choice;            // VIEW held on the course select: the other scenery for that game
    m3::scud_graft::Hook scud_hook;        // --scud-course
    m3::signs::Game signs;                 // Scud's roadside signs (scud_signs.h)
    m3::bowling::Game bowling;             // SUPER BEGINNER's pins (with --scud-course 4)
    std::shared_ptr<const std::vector<uint32_t>> hit_art;   // the tank's hit counters' row (SB's pack)
    bool bowling_on = false;
    std::vector<uint32_t> overlay_px;      // SB's bowling, over the game's layers (a shot's)
    bool start_link(m3::Model3&);
};

} // namespace cab
