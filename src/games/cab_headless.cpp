// Cab603's part of cab603_headless (cab_headless.h; core split step 6c,
// TECHNICAL 18). Our code (MIT).
#include "cab_headless.h"
#include "cab_prepare.h"
#include "daytona/hud_spread.h"
#include "daytona/d2_board.h"
#include "daytona/d2_eeprom.h"
#include "daytona/drive.h"
#include "daytona/race_log.h"
#include "daytona/racer.h"
#include "scud/course_pictures.h"
#include "core/board/model3.h"
#include "core/tools/picture_file.h"
#include "core/ui/logo.h"
#include "core/video/scene.h"
#include "core/video/vk_renderer.h"
#include <unistd.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace cab {

namespace {
std::vector<uint8_t> read_file(const std::string& p) {
    std::ifstream f(p, std::ios::binary);
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(f), {});
}
const bool no_signs = getenv("M3_NO_SIGNS") != nullptr;   // debug: the pack's recorded signs, as before
m3::DomePack dome;   // the dome or a Scud course's scenery (--dome, --scenery, --scud-course)
} // namespace

std::string Headless::usage() const {
    return "            [--link host|auto|ADDRESS] [--link-port P] [--link-count N]  (linked play, TECHNICAL 13)\n"
           "            [--course-pictures DIR]  (Scud's five course photos and cards, TECHNICAL 15)\n"
           "            [--dome | --dome-outdoor] [--make-dome]  (Battle on the Edge's dome in BEGINNER; its pack made, TECHNICAL 12)\n"
           "            [--scud-course N [--mirror] [--scud-rolling] [--scud-course-off F]] [--scenery N] [--make-scenery N]\n"
           "            [--scud-graft N FILE]  (Scud's courses in Daytona, TECHNICAL 15)\n"
           "            [--drive F]  (our autopilot steers player 1 along AI line 0 from frame F)\n"
           "            [--no-baked-light] [--no-flame-light]  (Scud packs' light along the track, torches)\n"
           "            [--live-shadows 1|2]  (every car casts its own shadow; 2: high)\n"
           "            [--reflections]  (the course mirrored in the cars' paint and glass)\n"
           "            [--wet-road]  (the ground wet: it mirrors what stands over it)  [--headlights]  (the cars' lamps, where a Scud course is dark)  [--no-full-sun]  (Daytona's sun held back)  [--no-window-glare]  (the cars' windows plain)\n";
}

bool Headless::arg(const std::string& a, const std::function<std::string()>& next) {
    if (a == "--drive") drive_from = strtoull(next().c_str(), nullptr, 0);   // steer the player along AI line 0 from that frame (laps in tests)
    else if (a == "--race") race_from = strtoull(next().c_str(), nullptr, 0);   // the racing driver from that frame (racer.h): wheel, gas and brake
    else if (a == "--no-baked-light") race_state.baked_light = false;   // Scud courses' cars without the light along the track (TECHNICAL 5d)
    else if (a == "--no-flame-light") race_state.flame_light = false;   // Scud's torches not lighting what is near (TECHNICAL 5d "Flame light")
    else if (a == "--live-shadows") race_state.car_shadow = std::clamp(atoi(next().c_str()), 1, 2);   // every car casts its own (1 on, 2 high; TECHNICAL 5d)
    else if (a == "--reflections") race_state.reflections = true;   // (core TECHNICAL 5s)
    else if (a == "--no-window-glare") race_state.window_glare = false;   // the cars' windows plain (TECHNICAL "The AI cars' windows")
    else if (a == "--no-full-sun") race_state.full_sun = false;   // Daytona's light held at 1 (TECHNICAL "Daytona's light past white")
    else if (a == "--headlights") race_state.headlights = true;   // (core TECHNICAL 5v)
    else if (a == "--wet-road") race_state.wet_road = true;   // (core TECHNICAL 5u)
    else if (a == "--link") link_to = next();
    else if (a == "--link-port") link_port = atoi(next().c_str());
    else if (a == "--link-count") link_count = atoi(next().c_str());
    else if (a == "--dome") use_dome = true;
    else if (a == "--dome-outdoor") use_dome = dome_outdoor = true;   // pack loaded, BEGINNER outdoor unless VIEW held at the select
    else if (a == "--make-dome") make_dome = true;
    else if (a == "--course-pictures") course_pics = next();   // stage 11 B: Scud's five course pictures into DIR
    else if (a == "--make-scenery") make_scenery = atoi(next().c_str());   // stage 11 B: a Scud course's scenery pack
    else if (a == "--scud-course") { scud_course = scenery = atoi(next().c_str()); use_dome = true; }
    else if (a == "--scud-rolling") scud_rolling = true;
    else if (a == "--scud-course-off") scud_off = atol(next().c_str());
    else if (a == "--mirror") scud_mirror = true;
    else if (a == "--scud-graft") { graft_n = atoi(next().c_str()); graft_file = next(); }
    else if (a == "--scenery") { scenery = atoi(next().c_str()); use_dome = true; }   // that pack drawn in place of PE's BEGINNER (a grafted Scud course)
    else return false;
    return true;
}

int Headless::job(const std::string& out) {
    if (graft_n >= 0) {   // stage 11 B: the graft as the program makes it, written for comparing
        std::vector<uint8_t> pe = read_file("data/dayto2pe/crom.bin"), sc = read_file("data/scudplus/crom.bin");
        m3::scud_graft::Graft g;
        std::string e;
        if (!m3::scud_graft::make(pe, sc, graft_n, g, e)) { fprintf(stderr, "%s\n", e.c_str()); return 1; }
        m3::scud_graft::write(g, pe);
        FILE* f = fopen(graft_file.c_str(), "wb");
        if (!f || fwrite(pe.data(), 1, pe.size(), f) != pe.size()) { fprintf(stderr, "%s: not written\n", graft_file.c_str()); return 1; }
        fclose(f);
        printf("course %d: %zu ranges written to %s\n", graft_n, g.rom.size(), graft_file.c_str());
        return 0;
    }
    if (!course_pics.empty()) {
        std::string e;
        auto t0 = std::chrono::steady_clock::now();
        const bool ok = ui::write_course_pictures("data/scudplus", course_pics, e);
        printf("%s (%.1f s)\n", ok ? ("written: " + course_pics + "/course0..4[_card].png").c_str() : e.c_str(),
               std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
        return ok ? 0 : 1;
    }
    if (!make_dome && make_scenery < 0) return -1;
    // stage 9: BotE run to its BEGINNER race; the dome pack written (stage 11 B: Scud's course)
    std::string e;
    auto t0 = std::chrono::steady_clock::now();
    const std::string path = getenv("M3_PACK_OUT") ? getenv("M3_PACK_OUT") : make_dome ? m3::dome_pack_path() : m3::scud_scenery_path(make_scenery);
    if (const char* d = getenv("M3_PACK_DUMP")) {   // debug: the run's 3D memories every N frames (from 2600) into --out
        const uint64_t every = strtoull(d, nullptr, 0);
        std::filesystem::create_directories(out);
        m3::scenery_debug_frame = [every, out](m3::Model3& b, uint64_t f) {
            // or that frame only; F-G: every N frames from F to G; F,G,..: those frames
            static uint64_t at = 0, at_end = 0;
            static std::vector<uint64_t> list;
            static const bool once = [] { if (const char* a = getenv("M3_PACK_DUMP_AT")) { char* e; at = strtoull(a, &e, 0); at_end = *e == '-' ? strtoull(e + 1, nullptr, 0) : at;
                for (list.push_back(at); *e == ','; ) list.push_back(strtoull(e + 1, &e, 0));
                if (list.size() < 2) list.clear(); } return true; }();
            (void)once;
            if (!list.empty() ? std::find(list.begin(), list.end(), f) != list.end()
                : at ? f >= at && f <= at_end && (f - at) % (every ? every : 1) == 0 : every && f >= 2600 && f % every == 0) { char n[64]; snprintf(n, sizeof n, "/f%05llu.pic", (unsigned long long)f); m3::dump_picture(b, out + n); }
        };
    }
    if (getenv("M3_PRINT_VPL")) {   // debug: the frame number between the viewports' light lines
        auto before = m3::scenery_debug_frame;
        m3::scenery_debug_frame = [before](m3::Model3& b, uint64_t f) {
            if (before) before(b, f);
            fprintf(stderr, "frame %llu\n", (unsigned long long)f);
        };
    }
    if (const char* r = getenv("M3_PACK_RAM_AT")) {   // debug: the run's main RAM at these frames (comma separated) -> --out/ramFFFFF.bin
        std::filesystem::create_directories(out);
        std::vector<uint64_t> at;
        for (const char* q = r; *q;) { char* e2; at.push_back(strtoull(q, &e2, 0)); q = *e2 == ',' ? e2 + 1 : e2; if (e2 == q && *q) break; }
        auto before = m3::scenery_debug_frame;
        m3::scenery_debug_frame = [before, at, out](m3::Model3& b, uint64_t f) {
            if (before) before(b, f);
            if (std::find(at.begin(), at.end(), f) == at.end()) return;
            char n[64]; snprintf(n, sizeof n, "/ram%05llu.bin", (unsigned long long)f);
            if (FILE* fp = fopen((out + n).c_str(), "wb")) { fwrite(b.ram.data(), 1, b.ram.size(), fp); fclose(fp); }
        };
    }
    if (const char* pt = getenv("M3_PRINT_TILE")) {   // debug: "L,C,R,NC,NR": frames where that block of tile map L (column C, row R; NC x NR) changes in the pack run (the words)
        std::vector<uint32_t> pats;
        for (const char* q = pt; *q;) { char* e2; pats.push_back(uint32_t(strtoul(q, &e2, 10))); q = *e2 == ',' ? e2 + 1 : e2; if (e2 == q && *q) break; }
        auto before = m3::scenery_debug_frame;
        m3::scenery_debug_frame = [before, pats](m3::Model3& b, uint64_t f) {
            if (before) before(b, f);
            static std::string last;
            std::string now;
            // pats: LAYER, COL0, ROW0, COLS, ROWS: the words of that block of the tile map
            const int L = int(pats[0]), c0 = int(pats[1]), r0 = int(pats[2]), nc = int(pats[3]), nr = int(pats[4]);
            for (int r = r0; r < r0 + nr; r++) {
                now += " |";
                for (int c = c0; c < c0 + nc; c++) {
                    const int i = L * 4096 + r * 64 + c;
                    const uint8_t* p = b.tile_ram.data() + ((i & ~1) * 2);
                    const uint32_t w = uint32_t(p[0]) | p[1] << 8 | p[2] << 16 | uint32_t(p[3]) << 24;
                    const uint16_t t = (i & 1) ? uint16_t(w) : uint16_t(w >> 16);
                    char n[16]; snprintf(n, sizeof n, " %04x", t); now += n;
                }
            }
            if (now != last) { fprintf(stderr, "tiles frame %llu:%s\n", (unsigned long long)f, now.empty() ? " none" : now.c_str()); last = now; }
        };
    }
    if (const char* pk = getenv("M3_PACK_POKE")) {   // debug: "F,ADDR,VALUE[,ADDR,VALUE..]" (hex address and 32-bit value) written into RAM at frame F of the pack run
        std::vector<uint32_t> v;
        for (const char* q = pk; *q;) { char* e2; v.push_back(uint32_t(strtoul(q, &e2, v.empty() ? 10 : 16))); q = *e2 == ',' ? e2 + 1 : e2; if (e2 == q && *q) break; }
        auto before = m3::scenery_debug_frame;
        m3::scenery_debug_frame = [before, v](m3::Model3& b, uint64_t f) {
            if (before) before(b, f);
            if (v.empty() || f != v[0]) return;
            for (size_t i = 1; i + 1 < v.size(); i += 2)
                for (int k = 0; k < 4; k++) if (v[i] + k < b.ram.size()) b.ram[v[i] + k] = uint8_t(v[i + 1] >> (24 - 8 * k));
        };
    }
    bool ok = make_dome ? m3::make_dome_pack("data/daytona2", path, e, [](float p) { printf("\rdome: %3.0f%%", p * 100); fflush(stdout); })
                        : m3::make_scenery_pack("data/scudplus", m3::scud_course_source(make_scenery), path, e,
                                                [](float p) { printf("\rscenery: %3.0f%%", p * 100); fflush(stdout); });
    printf("\n%s (%.1f s)\n", ok ? ("written: " + path).c_str() : e.c_str(),
           std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
    return ok ? 0 : 1;
}

// --link: the cabinets gathered before power on; the host MASTER, the others
// SLAVE with the host's settings record (TECHNICAL 13)
bool Headless::start_link(m3::Model3& b) {
    std::string err;
    const std::string& set = b.cfg.set;
    int port = link_port;
    if (link_to == "host") {
        if (!link.host(port, set, err)) { fprintf(stderr, "%s\n", err.c_str()); return false; }
        net::Beacon beacon;
        beacon.open_send(port);
        printf("link: hosting on port %d, waiting for %d cabinets\n", port, link_count);
        for (int waited = 0; link.joined() < link_count; waited++) {
            if (waited % 10 == 0) beacon.send(port, link.joined(), set, uint32_t(getpid()));
            if (link.take(100, err)) printf("link: cabinet %d joined\n", link.joined());
            else if (!err.empty()) { fprintf(stderr, "%s\n", err.c_str()); err.clear(); }
            if (waited > 1200) { fprintf(stderr, "link: nobody came\n"); return false; }
        }
        if (!m3::d2ee::valid(b.eeprom)) { fprintf(stderr, "link: the host's EEPROM holds no settings yet\n"); return false; }
        m3::d2ee::set_link_id(b.eeprom, 1);
        m3::d2ee::set_car_number(b.eeprom, 1);
        if (!link.start(m3::d2ee::record(b.eeprom), err)) { fprintf(stderr, "%s\n", err.c_str()); return false; }
    } else {
        std::string address = link_to;
        if (link_to == "auto") {
            net::Beacon beacon;
            net::Found f;
            if (!beacon.open_listen(port)) { fprintf(stderr, "link: cannot listen for hosts\n"); return false; }
            for (int i = 0; i < 100 && !beacon.poll(f); i++) usleep(100000);
            if (f.address.empty()) { fprintf(stderr, "link: no host found\n"); return false; }
            address = f.address; port = f.port;
            printf("link: found a host at %s:%d\n", address.c_str(), port);
        }
        if (!link.join(address, port, set, err)) { fprintf(stderr, "%s\n", err.c_str()); return false; }
        printf("link: joined %s:%d, waiting for the start\n", address.c_str(), port);
        while (!link.wait_start(100, err))
            if (!err.empty()) { fprintf(stderr, "%s\n", err.c_str()); return false; }
        m3::d2ee::set_record(b.eeprom, link.settings);
        m3::d2ee::set_link_id(b.eeprom, 2);
        m3::d2ee::set_car_number(b.eeprom, link.own());
    }
    printf("link: cabinet %d of %d\n", link.own(), link.count());
    b.comm.link = true;
    b.comm.port = &link;
    return true;
}

bool Headless::before_power(m3::Model3& board) {
    if (getenv("M3_TILE_WAIT")) board.tile_wait = true;   // debug: the tile chip's slow writes (core TECHNICAL 5)
    if (const char* g = getenv("M3_GAME_SETTINGS")) {   // debug: "difficulty,game_mode,coin" into the EEPROM before power on
        m3::D2Settings ds;
        if (m3::d2_get_settings(board.eeprom, ds)) {
            sscanf(g, "%d,%d,%d", &ds.difficulty, &ds.game_mode, &ds.coin_setting);
            printf("game settings: %s\n", m3::d2_set_settings(board.eeprom, ds) ? "written" : "not written");
        } else printf("game settings: the EEPROM holds none yet\n");
    }
    if (const char* g = getenv("M3_EEPROM_POKE")) {   // debug: "OFF=VAL,..." record bytes (both copies), the CRC made again
        using namespace m3::d2ee;
        for (const char* q = g; *q;) {
            int off = 0, val = 0, n = 0;
            if (sscanf(q, "%i=%i%n", &off, &val, &n) != 2) break;
            set(board.eeprom, off, uint8_t(val));
            q += n;
            if (*q == ',') q++;
        }
    }
    return link_to.empty() || start_link(board);
}

bool Headless::start(m3::Model3&, m3::VkRenderer& gpu, m3::Scene& scene, m3::Scene& prev) {
    scud_hook.rolling = scud_rolling;
    scud_hook.ask = scud_course >= 0;   // as the window: Daytona's select passed on its own once chosen
    if (!use_dome) return true;
    std::string e;
    const bool scud = scenery >= 0;
    dome.fill_flipbook_holes = !scud;   // (as the window: the dome's pack only)
    const std::string pack = getenv("M3_PACK_IN") ? getenv("M3_PACK_IN") : scud ? m3::scud_scenery_path(scenery) : m3::dome_pack_path();   // debug: another pack
    if (!dome.load(pack, scud ? "data/scudplus/vrom.bin" : "data/daytona2/vrom.bin", e)) {
        fprintf(stderr, "--dome / --scenery: %s (make it with --make-dome / --make-scenery N)\n", e.c_str());
        return false;
    }
    if (scud) { dome.map_node = m3::scud_map_node(scenery); dome.own_light = !getenv("M3_PE_LIGHT"); }   // Scud's HUD map and lighting in place of PE's (M3_PE_LIGHT debug: PE's)
    printf("dome: %zu sections, %zu camera positions\n", dome.sections.size(), dome.samples());
    m3::race_extras(scene).pack = m3::race_extras(prev).pack = dome_outdoor ? nullptr : &dome;
    if (getenv("M3_CHALLENGE")) m3::race_extras(scene).challenge = true;   // debug: a --from-3d picture of a CHALLENGE race (it has no RAM to tell)
    gpu.graft_sheet[0] = dome.mem.texture_ram[0].data();
    gpu.graft_sheet[1] = dome.mem.texture_ram[1].data();
    gpu.graft_dirty = true;
    return true;
}

void Headless::inputs(m3::Model3& board) {
    scud_hook.inputs(board);
    if (drive_from && board.frame >= drive_from && !scud_hook.asking && !scud_hook.passing) m3::drive(board, board.frame % (getenv("M3_DRIVE_EVERY") ? atoi(getenv("M3_DRIVE_EVERY")) : 300) == 0);
    if (race_from && board.frame >= race_from && !scud_hook.asking && !scud_hook.passing) m3::race(board);
    if (const char* bl = getenv("M3_PRINT_BLINK")) {   // debug, PE: cars within 80 units drawn, then not for 1-5 frames, then drawn (LOD byte +0x108; TECHNICAL 15)
        static uint32_t shown[40], gone[40], blinks, near_frames, from = uint32_t(atoi(bl));
        static uint64_t last = 0;
        if (board.frame != last && board.frame >= from) {
            last = board.frame;
            const float px = m3::drive_busf(board, 0x501080 + 0x1C), pz = m3::drive_busf(board, 0x501080 + 0x24);
            for (uint32_t k = 1; k < 40; k++) {
                const uint32_t c = 0x501080 + k * 0x1000;
                const float dx = m3::drive_busf(board, c + 0x1C) - px, dz = m3::drive_busf(board, c + 0x24) - pz;
                const bool on = board.ram[c + 0x108] != 0, near = dx * dx + dz * dz < 80.f * 80.f;
                // the section test 0x54B9C: the camera's section (view object [0x7379C8] +6, a quad, through e10) in the car's row (+0x10)
                const uint32_t quad = m3::drive_bus32(board, m3::drive_bus32(board, 0x7379C8) + 4) & 0xFFFF;
                const uint32_t sec = m3::drive_bus32(board, m3::drive_bus32(board, 0x105FA8) + 4 + 2 * quad) >> 16;
                const bool seen = m3::drive_bus32(board, m3::drive_bus32(board, c + 0x10) + 4 * (sec >> 5)) >> (sec & 31) & 1;
                if (!on && near && gone[k] == 0 && shown[k] && blinks < 10) printf("  frame %llu car %u hidden: section test %s (camera section %u)\n", (unsigned long long)board.frame, k, seen ? "passes" : "fails", sec);
                if (on) {
                    if (gone[k] >= 1 && gone[k] <= 5 && shown[k] >= 3 && near) {
                        blinks++;
                        if (blinks <= 10) printf("blink frame %llu car %u gone %u frames, %.0f units\n", (unsigned long long)board.frame, k, gone[k], std::sqrt(dx * dx + dz * dz));
                    }
                    if (gone[k]) shown[k] = 0;
                    shown[k]++, gone[k] = 0;
                } else if (shown[k]) gone[k]++;
                if (near && on) near_frames++;
            }
            if (board.frame % 1000 == 0) printf("blinks by frame %llu: %u (car-frames drawn near %u)\n", (unsigned long long)board.frame, blinks, near_frames);
        }
    }
}

void Headless::after_frame(m3::Model3& board) {
    if (board.cfg.set == "dayto2pe") m3::race_log(board);
    dome_choice.frame(board.ram.data(), board.inputs.in2);
    static const bool print_mode = getenv("M3_PRINT_MODE") != nullptr;   // debug: PE's game mode / submode (0x105005 / 0x105006) when they change
    if (print_mode) {
        static uint16_t last = 0xffff;
        const uint16_t now = uint16_t(board.ram[0x105005] << 8 | board.ram[0x105006]);
        if (now != last) printf("mode %llu %02x %02x\n", (unsigned long long)board.frame, now >> 8, now & 0xff);
        last = now;
    }
    static const bool print_close = getenv("M3_PRINT_CLOSE") != nullptr;   // debug: pairs of cars within 2.5 (x, z) of each other
    if (print_close) {
        static std::vector<float> pl, last;
        m3::bowling::car_places(board, pl, last);
        for (size_t a = 0; a < pl.size() / 6; a++)
            for (size_t c = a + 1; c < pl.size() / 6; c++) {
                const float dx = pl[c * 6] - pl[a * 6], dz = pl[c * 6 + 2] - pl[a * 6 + 2], d = std::sqrt(dx * dx + dz * dz);
                if (d < 2.5f && std::fabs(pl[c * 6 + 1] - pl[a * 6 + 1]) < 3) printf("close %llu car %zu %zu d %.2f\n", (unsigned long long)board.frame, a, c, d);
            }
    }
    if (scud_course >= 0) {
        static std::vector<uint8_t> scud_rom = read_file("data/scudplus/crom.bin");
        static std::vector<uint8_t> crom0 = board.crom;   // Daytona's own, to check the undo
        const int was = scud_hook.racing();
        const bool sel = scud_hook.at_select;
        static bool hid = false;   // the last frame's unseen()
        if (scud_off >= 0 && long(board.frame) >= scud_off) scud_hook.ask = false;
        scud_hook.frame(board, [&](int n, m3::scud_graft::Graft& g) {
            std::string e;
            if (auto& d2 = m3::d2_board(board); !d2.race_music.present() && d2.race_music.load("data/scudplus")) d2.race_music.reset();   // its race tunes
            if (m3::scud_graft::make(board.crom, scud_rom, n, g, e)) return true;
            fprintf(stderr, "%s\n", e.c_str());
            return false;
        });
        m3::d2_board(board).special_sounds(board, "data/scudplus", scud_hook.special_now(board) >= 0 || (scud_hook.signs() && !no_signs), scud_hook.sounds);   // the signs hit, SB's special: Scud's sound board
        if (scud_hook.asking) {
            printf("frame %llu: Daytona's course select: Scud course %d chosen\n", (unsigned long long)board.frame, scud_course);
            scud_hook.choose(scud_course, scud_mirror);
        }
        if (scud_hook.at_select && !sel)
            printf("frame %llu: Daytona's course select (%s)\n", (unsigned long long)board.frame, scud_hook.ask ? "ours asks" : "Daytona's own");
        if (!scud_hook.at_select && sel)
            printf("frame %llu: Daytona's course select left\n", (unsigned long long)board.frame);
        if (hid && !scud_hook.unseen())
            printf("frame %llu: Daytona's select gone (the window shows the game again)\n", (unsigned long long)board.frame);
        hid = scud_hook.unseen();
        if (scud_hook.racing() != was)
            printf("frame %llu: %s\n", (unsigned long long)board.frame,
                   scud_hook.racing() >= 0 ? ("Scud course " + std::to_string(scud_hook.racing()) + " grafted in" + (scud_hook.graft.levels.empty() ? std::string() : ", " + std::to_string(scud_hook.graft.levels.size()) + " cells where its road passes over itself")).c_str()
                   : board.crom == crom0 ? "Daytona's BEGINNER back (ROM as before)" : "Daytona's BEGINNER back, ROM DIFFERS");
    }
    // SUPER BEGINNER's bowling pins (scud_bowling.h): while that Scud course is raced
    const bool was_on = bowling_on;
    bowling_on = scud_course >= 0 && scud_hook.racing() == m3::bowling::COURSE && !getenv("M3_NO_BOWLING");
    if (bowling_on && !was_on) bowling.reset();   // a new game each time it is raced
    if (bowling_on && !bowling.art && !dome.hud_art.empty()) bowling.art = std::make_shared<const std::vector<uint32_t>>(dome.hud_art);   // Scud's pin map art
    if (bowling_on && !hit_art && !dome.hit_art.empty()) hit_art = std::make_shared<const std::vector<uint32_t>>(dome.hit_art);   // the tank's hit row (plan step 5g)
    if (bowling_on && scud_hook.toy_kinds.empty()) scud_hook.toy_kinds = dome.toy_kinds;
    if (bowling_on) bowling.frame(board);
    if (scud_hook.signs() && !no_signs) signs.frame(board, scud_hook.graft.signs, scud_hook.sounds);   // Scud's roadside signs
}

void Headless::scene(m3::Model3& board, m3::Scene& scene) {
    m3::RaceExtras& rx = m3::race_extras(scene);   // Daytona's additions to the walk: the pack, toys, the car shadow (race_extras.h)
    rx.st = &race_state;
    if (use_dome) rx.pack = (scud_course >= 0 ? scud_hook.racing() >= 0 : dome_choice.dome(!dome_outdoor)) ? &dome : nullptr;
    scene.recolour.clear();   // PE's select corners blue: the dome chosen, a special car asked
    if (use_dome && dome_choice.blue) scene.recolour.push_back({m3::PE_SELECT_CORNERS, 0x0000ff});
    if (scud_hook.special_asked(board)) scene.recolour.push_back({m3::PE_CAR_CORNERS, 0x0000ff});
    rx.objects.clear();
    rx.objects_hide.clear();
    if (bowling_on) { bowling.objects(rx.objects); rx.objects_hide = {m3::bowling::PIN_NODE}; }
    if (rx.pack && scud_hook.signs() && !no_signs) { signs.objects(scud_hook.graft.signs, rx.objects); rx.objects_hide = scud_hook.graft.signs.nodes; }
    if (rx.pack) rx.pack->track_at(board.frame, rx.objects);   // SB's cat and rat, on their own clock
    rx.toy_cars.clear();
    rx.toy_lifts.clear();
    static const bool no_toys = getenv("M3_NO_TOYS") != nullptr;   // debug: Daytona's own AI cars on SB
    static std::vector<float> toy_last, lift_last;
    if (bowling_on && !no_toys) { m3::bowling::car_places(board, rx.toy_cars, toy_last); m3::bowling::car_lifts(board, rx.toy_lifts, lift_last); }
    else { toy_last.clear(); lift_last.clear(); }   // SB's toys in place of the AI cars
    static std::vector<float> player_last;   // the player's car's place at the last picture (its shadow)
    rx.attract = board.cfg.step >= 0x20 && board.ram[m3::PE_MODE] < 0x0c;
    rx.challenge = !rx.attract && board.cfg.step >= 0x20 && board.ram[m3::PE_RACE_COURSE] == 0;
    if (board.cfg.step >= 0x20) m3::bowling::car_places(board, rx.player_car, player_last, 1);
    else { rx.player_car.clear(); player_last.clear(); }
    if (race_state.headlights && board.cfg.step >= 0x20 && rx.pack) m3::bowling::car_ways(board, rx.lamp_cars);
    else rx.lamp_cars.clear();
    scene.mirror = scud_hook.mirrored(board);
    scene.map_node = m3::PE_MAP_NODE;   // PE's HUD map: flipped about its own middle in a mirrored race
    rx.player_toy = no_toys ? -1 : scud_hook.special_drawn(board);
    rx.player_toy_goal = board.ram[0x105005] >= 0x12;   // GOAL! on: the orbit round the toy pushed out
    scud_hook.lap_board(board, rx.board_done, rx.board_laps);   // Scud's LED lap board (bug 24)
    rx.board_frame = board.frame;
    rx.player_boost = rx.player_toy >= 0 && scud_hook.boosting();
    if (rx.pack && rx.player_toy >= 0 && scud_hook.sp.shell.live) {   // the tank's shell (plan step 5c)
        const auto& sh = scud_hook.sp.shell;
        rx.pack->shells_at({sh.p[0], sh.p[1], sh.p[2], sh.v[0], sh.v[1], sh.v[2]}, rx.objects);
    }
}

void Headless::from_3d(m3::Model3& board, m3::Scene& scene) {
    if (getenv("M3_RECORD_TEST")) {   // debug: the dome recorder on this frame
        m3::SectionRecord rec;
        const std::string which = getenv("M3_RECORD_TEST");   // bote (1), pe, scud
        rec.ranges = which == "pe" ? std::vector<std::pair<uint32_t, uint32_t>>{{m3::PE_COURSE_LO, m3::PE_COURSE_HI}}
                   : which == "scud" ? m3::scud_course_source(0).ranges : m3::bote_dome_source().ranges;
        m3::Scene::record(board.real3d, rec);
        printf("record: %zu sections, camera %.1f %.1f %.1f\n", rec.nodes.size(), rec.cam[0], rec.cam[1], rec.cam[2]);
        if (rec.have_light)
            printf("  light: sun (world) %.3f %.3f %.3f x%.3f ambient %.3f; fog %.3f %.3f %.3f density %g start %.3f ambient %.3f\n",
                   rec.light[0], rec.light[1], rec.light[2], rec.light[3], rec.light[4], rec.light[5], rec.light[6], rec.light[7],
                   rec.light[8], rec.light[9], rec.light[10]);
    }
    if (const char* pc = getenv("M3_PLAYER_CAR")) {   // debug: the player's car place (a .pic lacks it; M3_PRINT_SHADOW lists the bodies met)
        float x, y, z;
        if (sscanf(pc, "%f,%f,%f", &x, &y, &z) == 3) m3::race_extras(scene).player_car = {x, y, z, x, y, z};
    }
    m3::race_extras(scene).st = &race_state;   // Daytona's additions to the walk (race_extras.h)
}

void Headless::below(m3::Model3&, const m3::Scene& scene, uint32_t* px, int width) {
    if (const m3::RaceExtras* rs = m3::race_extras(scene); rs && rs->pack) m3::draw_sky(*rs->pack, rs->sky_x, scene, px, width);   // SB's sky (the pack's)
    m3::film_bar_sides(scene, px, width);   // the staff roll, wide
}

const uint32_t* Headless::overlay(m3::Model3& board, int width) {
    m3::bowling::Hud hud = scud_hook.staff_roll(board) ? m3::bowling::Hud{} : bowling.hud();
    hud.hits_on = bowling_on && scud_hook.special_now(board) == 2 && scud_hook.race_shown(board);   // the tank's hit counters
    if (hud.hits_on) { std::copy(scud_hook.sp.hits, scud_hook.sp.hits + 3, hud.hits); hud.hit_art = hit_art; }
    if (!bowling_on || !hud.shown()) return nullptr;
    // SB's bowling (ours, over the game's layers, spread on its own)
    overlay_px.assign(size_t(width) * 384, 0);
    hud.mirror = scud_hook.mirrored(board);
    m3::bowling::draw_hud(hud, overlay_px.data(), width);
    return overlay_px.data();
}

ui::LogoBoard Headless::logo_board() { return cab::logo_board(); }

} // namespace cab
