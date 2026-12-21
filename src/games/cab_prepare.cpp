#include "cab_prepare.h"
#include "daytona/d2_board.h"
#include "daytona/d2_eeprom.h"
#include "daytona/dome.h"
#include "scud/course_pictures.h"
#include "scud/scenery_packs.h"
#include "../core/board/model3.h"
#include <cstdio>

namespace cab {

ui::LogoBoard logo_board() {
    ui::LogoBoard lb;
    lb.attach = [](m3::Model3& b) { m3::d2_attach(b); };   // Cab603's hooks (d2_board.h)
    // a new EEPROM: the game wrote its settings (LINK ID MASTER, which waits
    // for the link): LINK ID SINGLE (as the course pictures)
    lb.first_boot = [](m3::Model3& b, std::string& err) {
        if (!m3::d2ee::valid(b.eeprom)) { err = "its settings were not written"; return false; }
        m3::d2ee::set_link_id(b.eeprom, 0);
        return true;
    };
    return lb;
}

std::string game_title(const std::string& set) {
    return set == "dayto2pe" ? "Daytona USA 2" : set == "scudplus" ? "Scud Race Plus" : set;
}

void add_prepare_jobs(ui::Preparer& prep, const std::string& data_root, m3::SceneryPacks& packs, PrepareHooks hooks) {
    prep.logo_board = logo_board();
    prep.title = game_title;
    prep.source_sets = {"daytona2"};   // Battle on the Edge: the dome's ROMs, no game of its own

    // the dome (TECHNICAL 12), from daytona2's ROMs
    ui::PrepareJob dome;
    dome.key = "dome";
    dome.name = "Battle on the Edge's dome (Beginner's other scenery)";
    dome.when = "daytona2";
    dome.thread = "dome maker";
    dome.needed = []() { return !m3::DomePack::current(m3::dome_pack_path()); };
    const std::string bote = data_root + "/daytona2";
    dome.run = [bote, hooks](std::string& e, const std::function<void(float)>& progress) {
        printf("the dome: making it (about a minute, once)\n");
        const bool ok = m3::make_dome_pack(bote, m3::dome_pack_path(), e, progress) && hooks.dome_load(e);
        if (!ok) { fprintf(stderr, "the dome: %s\n", e.c_str()); return false; }
        printf("the dome: ready\n");
        if (hooks.dome_ready) hooks.dome_ready();
        return true;
    };
    prep.register_job(std::move(dome));

    // Scud Race's course pictures (TECHNICAL 15)
    const std::string scud = data_root + "/scudplus";
    ui::PrepareJob pics;
    pics.key = "pictures";
    pics.name = "Scud Race: the course pictures";
    pics.when = SCUD_COURSES;
    pics.thread = "course pictures";
    pics.needed = [scud]() { return !ui::course_pictures_made(scud); };
    pics.run = [scud, hooks](std::string& e, const std::function<void(float)>&) {
        const bool ok = ui::write_course_pictures(scud, scud, e);
        if (!ok) fprintf(stderr, "course pictures: %s\n", e.c_str());
        else { printf("course pictures: made\n"); if (hooks.pictures_made) hooks.pictures_made(); }
        return ok;
    };
    prep.register_job(std::move(pics));

    // its five scenery packs, on SceneryPacks' makers
    static const char* const COURSE_NAMES[m3::SceneryPacks::COURSES] = {"Beginner Day", "Medium", "Beginner Night", "Expert", "Super Beginner"};   // Scud's course index
    ui::PrepareGroup g;
    g.when = SCUD_COURSES;
    m3::SceneryPacks* p = &packs;
    g.missing = [p]() {
        for (int n = 0; n < m3::SceneryPacks::COURSES; n++)
            if (p->state(n) != m3::SceneryPacks::FAILED && !m3::DomePack::current(m3::scud_scenery_path(n))) return true;
        return false;
    };
    g.show = []() {
        for (int n = 0; n < m3::SceneryPacks::COURSES; n++)
            if (!m3::DomePack::current(m3::scud_scenery_path(n))) return true;
        return false;
    };
    g.start = [p]() { p->make_missing(); };
    g.count = []() { return int(m3::SceneryPacks::COURSES); };
    g.row = [p](int n, std::string& name, int& state, float& progress) {
        const auto st = p->state(n);
        state = st == m3::SceneryPacks::MAKING ? ui::Preparer::MAKING : st == m3::SceneryPacks::MADE ? ui::Preparer::DONE
              : st == m3::SceneryPacks::FAILED ? ui::Preparer::FAILED : ui::Preparer::WAITING;
        progress = p->progress(n);
        name = std::string("Scud Race: ") + COURSE_NAMES[n] + "'s scenery";
    };
    prep.register_group(std::move(g));
}

} // namespace cab
