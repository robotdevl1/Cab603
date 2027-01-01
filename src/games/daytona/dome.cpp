// The dome pack (TECHNICAL.md 12): made by running Battle on the Edge on
// our board to its BEGINNER race, the way cab603_headless's study runs did.
#include "dome.h"
#include "race_extras.h"
#include "d2_board.h"
#include "core/platform/threads.h"
#include "light_bake.h"
#include "core/platform/fs.h"
#include "core/video/scene.h"
#include "core/video/tilegen.h"
#include "core/board/model3.h"
#include "d2_eeprom.h"
#include <algorithm>
#include <functional>
#include <map>
#include <set>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <unordered_map>
#include <sys/stat.h>
#include <thread>

namespace m3 {

namespace {
constexpr uint32_t MAGIC = 0x454d4f44;   // "DOME"
constexpr uint32_t VERSION = 21;   // 2: instances (node + matrix); 3: long sibling chains walked whole; 4: the board's step; 5: lighting per sample; 6: Scud runs steered round the course, no priority-3 viewports; 7: objects outside the ranges; 8: tile art (SB's pin map); 9: tracks (SB's cat and rat); 10: SB's toy cars; 11: the light of a steady viewport (not an animated one); 12: Scud's runs through the pit lane; 13: light probes along the track; 14: baked light on the scenery (vlight); 15: MEDIUM's and EXPERT's runs round once more (their last straight on the racing line); 16: SB's sky (sky_art); 17: SB's bus a toy (the sea's range left out there); 18: SB's special cars (toy kinds 0-3, the cat's poses as a cycle: toy_cycle; Scud's chase camera: toy_cam); 19: the rocket's flame and the tank's shell (toy kinds 0xF0, 0xF1); 20: the tank's hit counters' row (hit_art); 21: Scud's pit crew and wheels left out (bug 19)
// the pack runs' clock, fixed (as cab603_headless and the logo maker: 2000-01-01).
// Read from the host's, BotE's birds and rival cars came out differently each
// time a pack was made (the clock seeds the game's chance); fixed, a pack is
// the same file on every machine (TECHNICAL 12 "A pack made twice")
constexpr time_t PACK_CLOCK = 946684800;
constexpr int K_NEAREST = 12;            // samples whose sections are drawn together
constexpr float PLAY_NEAR = 120.0f;      // the playhead goes on while its camera is this near ours
constexpr size_t PLAY_ROOM = 300;        // it starts again at the nearest sample with this many after it
constexpr float PLAY_SYNC = 6.0f;        // further from its camera than this, it moves to the nearest sample close by
constexpr int64_t PLAY_BACK = 60, PLAY_AHEAD = 300;   // (that many samples back and ahead: the same lap of the recording)
constexpr float PLAY_FAR = 12.0f;        // none of those this near: the recording went another way there (the pit lane): a near sample of another lap
// PLAY_FIRST: the playhead never takes sample 0. The recorder's first frame
// has none of the moving sections it found from the second on (the dome's:
// 24 against 30, no waterfall ring). The big waterfall after the Troop sign
// is near the recording's start; on a line wide of recorded lap 1 there
// (12.8 away, over PLAY_FAR) the nearest sample was sample 0, ahead of the
// car, and the playhead stepped to 1 and went back to 0 each frame: the
// waterfall went out for 7 frames, on laps that ran wide there (the
// maintainer's log, 2026-12-11; TECHNICAL 15 "The waterfall goes out").
constexpr uint32_t OBJ_STILL = 8;        // an object seen in fewer samples is moving (make_scenery_pack)

template <class T> bool put(FILE* f, const std::vector<T>& v) {
    uint64_t n = v.size();
    return fwrite(&n, 8, 1, f) == 1 && (n == 0 || fwrite(v.data(), sizeof(T), n, f) == n);
}
template <class T> bool get(FILE* f, std::vector<T>& v, uint64_t max) {
    uint64_t n = 0;
    if (fread(&n, 8, 1, f) != 1 || n > max) return false;
    v.resize(n);
    return n == 0 || fread(v.data(), sizeof(T), n, f) == n;
}
} // namespace

// ranges of nodes from a debug switch (LO-HI,.. in hex; read once by the callers)
using NodeRanges = std::vector<std::pair<uint32_t, uint32_t>>;
static NodeRanges node_ranges(const char* name) {
    NodeRanges v;
    const char* q = getenv(name);
    unsigned lo = 0, hi = 0;
    for (int n = 0; q && sscanf(q, "%x-%x%n", &lo, &hi, &n) == 2;) { v.push_back({lo, hi}); q += n; if (*q == ',') q++; }
    return v;
}
static bool within(const NodeRanges& v, uint32_t node) {
    for (const auto& [lo, hi] : v) if (node >= lo && node < hi) return true;
    return false;
}

// the scene walk's extras (scene_extras.h; TECHNICAL 18 "The core split,
// step 3a"): PE's BEGINNER course sections (and then its fences) give way to
// the pack's; not in the cars' viewports, where the Hornet's parts lie in the
// fence range. state bit 0: the course was met this walk
SceneExtras::At DomePack::at_node(NodeAsk& a, bool cars_viewport, bool attract, bool challenge) const {
    if (challenge) {
        if ((a.addr >= PE_TUNNEL_LO && a.addr < PE_TUNNEL_HI) || (a.addr >= PE_CHALLENGE_MAP_LO && a.addr < PE_CHALLENGE_MAP_HI)) return At::Walk;
        // the open ramp from the tunnel up to the oval, in BEGINNER's range: its road, its two walls,
        // then the ground where it joins the oval before the pit (whole sections); 0x90dc0 the road just
        // outside the tunnel, 0x909ec, 0x90e7e and 0x91982 the right wall, the last four the ground behind the left barrier
        for (uint32_t n : {0x90a8cu, 0x90b54u, 0x90d34u, 0x91144u, 0x9085cu, 0x916eeu, 0x915b8u, 0x91694u, 0x90dc0u, 0x909ecu, 0x90e7eu, 0x91982u,
                           0x91b08u, 0x919c8u, 0x918a6u, 0x9187eu}) if (a.addr == n) return At::Walk;
        static const NodeRanges keep = node_ranges("M3_DOME_KEEP");   // debug: LO-HI,..: PE's sections of those ranges kept in CHALLENGE too
        if (within(keep, a.addr)) return At::Walk;
    }
    if (a.addr == PE_MAP_NODE && map_node) {
        // a Scud course's HUD map in place of PE's BEGINNER map: Scud's node
        // walked in its memories under PE's map matrix (both in world
        // coordinates; the graft fits PE's scale and centre to Scud's road)
        a.mem = &mem;
        a.node = map_node;
        return At::Swap;
    }
    const bool course = a.addr >= PE_COURSE_LO && a.addr < PE_COURSE_HI;
    // the attract's low camera looks up past the top of the dome's sky, onto a black backdrop (a race's is
    // blue): PE's own sky stays behind it (issue #15). Its sections: one sky tile or a few each
    static constexpr uint32_t sky[] = {0x91464, 0x92bde, 0x93b4c, 0x946dc, 0x951b8, 0x951cc};
    if (attract && ((a.addr >= PE_SKY_LO && a.addr < PE_SKY_HI) || std::find(std::begin(sky), std::end(sky), a.addr) != std::end(sky))) return At::Walk;
    bool fences = a.addr >= PE_FENCES_LO && a.addr < PE_FENCES_HI && !cars_viewport;
    if (fences && attract)   // its own models lie among them (issue #15)
        fences = (a.addr >= PE_FENCES_ONLY_LO && a.addr < PE_FENCES_ONLY_HI) || (a.addr >= PE_AIRCRAFT_LO && a.addr < PE_AIRCRAFT_HI) || a.addr == PE_BARRIER;
    if (course) *a.state |= 1;
    return course || (fences && (*a.state & 1)) ? At::Replace : At::Walk;
}

// the pack's sections for this camera, in BotE's (or Scud's) memories, then
// ours (x.objects, world matrices as the pack's)
void DomePack::substitute(const RaceExtras& x, const float cam[3], const float view[4][4], bool baked_light, Substitute& out) const {
    static thread_local std::vector<uint32_t> list;
    choose(cam, list);
    board_now(list, x.board_done, x.board_laps, x.board_frame);
    static const bool print = getenv("M3_PRINT_DOME") != nullptr;
    if (!sky_art.empty() && x.sky_x < 0) {
        // SUPER BEGINNER's sky layer (TECHNICAL 15 "SB's sky through the
        // windows"): Scud scrolls it 1536 pixels a turn of the camera's
        // heading (the 512-pixel strip three times round), x = -heading
        const float yaw = std::atan2(view[0][2], view[0][0]);
        x.sky_x = int(std::lround(-yaw * (1536.0f / 6.2831853f))) & 511;
        if (print) fprintf(stderr, "dome sky: heading %.1f, x %d\n", yaw * 57.29578f, x.sky_x);
    }
    if (const float* l = light_here()) {
        if (print) fprintf(stderr, "dome light: sample %lld sun %.3f %.3f %.3f int %.3f amb %.3f fog %.3f %.3f %.3f d %.5f s %.3f a %.3f\n",
                           (long long)nearest, l[0], l[1], l[2], l[3], l[4], l[5], l[6], l[7], l[8], l[9], l[10]);
        out.light = l;
    }
    out.mem = &mem;
    const bool vl = baked_light && vlight_first.size() == sections.size() + 1;
    static const std::vector<uint32_t> drop = [] {   // the pack's nodes left out in CHALLENGE (debug: M3_DOME_DROP=LO-HI,..: those ranges' too)
        // what stands across the ramp's end (BotE has no CHALLENGE, so no junction there): four
        // cones, two fences, a red lorry, three parked cars, grass, a kerb, the car park's ground, a wall, its apron;
        // then four more fences across the road, two lorries through its left barrier, three cones
        std::vector<uint32_t> v = {0xb81f0, 0xb8204, 0xb8218, 0xb822c, 0xb8402, 0xb8466, 0xc2396, 0xc1414, 0xc143c, 0xc1450,
                                   0xc86d6, 0xc97b6, 0xc97c0, 0xc9856, 0xc9b1c,
                                   0xb83ee, 0xb8416, 0xb842a, 0xb847a, 0xc236e, 0xc23be, 0xb81c8, 0xb81dc, 0xb8240};
        for (const auto& [lo, hi] : node_ranges("M3_DOME_DROP")) for (uint32_t n = lo; n < hi && v.size() < 0x10000; n++) v.push_back(n);
        std::sort(v.begin(), v.end());
        return v;
    }();
    if (x.challenge) out.hide = drop;
    for (uint32_t i : list) {
        if (i >= course_sections && std::find(x.objects_hide.begin(), x.objects_hide.end(), sections[i]) != x.objects_hide.end()) continue;   // ours instead (x.objects)
        Item it{sections[i], &mats[size_t(i) * 12], nullptr, 0};
        if (vl) {
            it.light_polys = vlight_first[i + 1] - vlight_first[i];
            if (it.light_polys) it.light = &vlight[size_t(vlight_first[i]) * 8];
        }
        // MEDIUM's stone head stands under the hall's roof: the bake took its light to a third,
        // where Scud lights it fully (TECHNICAL 5d "The head left out of the baked light")
        if (sections[i] == SCUD_MEDIUM_HEAD) it.light = nullptr;
        out.items.push_back(it);
    }
    for (const auto& o : x.objects) {
        Item it{o.node, o.m, nullptr, 0};
        if (const int64_t i = vl && o.has_home ? recorded_at(o.node, o.home) : -1; i >= 0) {   // the light baked for it where it stood
            it.light_polys = vlight_first[size_t(i) + 1] - vlight_first[size_t(i)];
            if (it.light_polys) it.light = &vlight[size_t(vlight_first[size_t(i)]) * 8];
        }
        out.items.push_back(it);
    }
}

int64_t DomePack::recorded_at(uint32_t node, const float at[3]) const {
    struct Known { const DomePack* pack; size_t n; uint32_t node; float at[3]; int64_t i; };
    static thread_local std::vector<Known> known;   // (a few dozen places; the pack's list is long)
    for (const Known& k : known)
        if (k.pack == this && k.n == sections.size() && k.node == node && !std::memcmp(k.at, at, sizeof k.at)) return k.i;
    int64_t found = -1;
    for (size_t i = course_sections; i < sections.size() && found < 0; i++) {
        const float* m = &mats[i * 12];
        if (sections[i] == node && std::fabs(m[9] - at[0]) < 0.1f && std::fabs(m[10] - at[1]) < 0.1f && std::fabs(m[11] - at[2]) < 0.1f) found = int64_t(i);
    }
    if (known.size() > 256) known.clear();
    known.push_back({this, sections.size(), node, {at[0], at[1], at[2]}, found});
    return found;
}

void DomePack::choose(const float cam[3], std::vector<uint32_t>& out) const {
    out.clear();
    static const bool all = getenv("M3_DOME_ALL") != nullptr;   // debug: every section, no choice
    if (all) { for (uint32_t i = 0; i < sections.size(); i++) out.push_back(i); return; }
    const size_t n = samples();
    if (!n || !words) return;
    // the K nearest samples (laps pass the same places: near ones from each)
    std::pair<float, uint32_t> best[K_NEAREST];
    int have = 0;
    for (size_t i = 0; i < n; i++) {
        const float* c = &cams[i * 3];
        float d = (c[0] - cam[0]) * (c[0] - cam[0]) + (c[1] - cam[1]) * (c[1] - cam[1]) + (c[2] - cam[2]) * (c[2] - cam[2]);
        if (have < K_NEAREST) { best[have++] = {d, uint32_t(i)}; std::push_heap(best, best + have); }
        else if (d < best[0].first) { std::pop_heap(best, best + have); best[have - 1] = {d, uint32_t(i)}; std::push_heap(best, best + have); }
    }
    static const bool print = getenv("M3_PRINT_DOME") != nullptr;   // debug: the camera, the nearest samples
    if (print) {
        std::sort_heap(best, best + have);
        fprintf(stderr, "dome: camera %.1f %.1f %.1f, nearest samples %u (%.1f) .. %u (%.1f)\n", cam[0], cam[1], cam[2],
                best[0].second, std::sqrt(best[0].first), best[have - 1].second, std::sqrt(best[have - 1].first));
    }
    static const std::pair<uint32_t, uint32_t> obj_hide = [] {   // debug: M3_OBJ_HIDE=LO-HI: objects of those nodes not drawn
        unsigned lo = 0, hi = 0;
        if (const char* h = getenv("M3_OBJ_HIDE")) sscanf(h, "%x-%x", &lo, &hi);
        return std::pair<uint32_t, uint32_t>(lo, hi);
    }();
    static const std::pair<uint32_t, uint32_t> sec_hide = [] {   // debug: M3_SEC_HIDE=LO-HI: moving course sections of those nodes not drawn (which is which)
        unsigned lo = 0, hi = 0;
        if (const char* h = getenv("M3_SEC_HIDE")) sscanf(h, "%x-%x", &lo, &hi);
        return std::pair<uint32_t, uint32_t>(lo, hi);
    }();
    auto hidden = [&](uint32_t i) { return i >= course_sections ? sections[i] >= obj_hide.first && sections[i] < obj_hide.second : sections[i] >= sec_hide.first && sections[i] < sec_hide.second; };
    std::vector<uint64_t> u(words, 0);
    uint32_t nearest = best[0].second;   // (if the recording is shorter than PLAY_ROOM)
    float nd = best[0].first;
    for (int k = 0; k < have; k++) {
        const uint64_t* b = &bits[size_t(best[k].second) * words];
        for (uint32_t w = 0; w < words; w++) u[w] |= b[w];
        if (best[k].first < nd || (best[k].first == nd && best[k].second < nearest)) { nd = best[k].first; nearest = best[k].second; }
    }
    // and all within `reach` of the nearest's distance (the dome's; TECHNICAL 12 "Pieces that pop
    // in on another line"): the 12 are a few units of one lap, and BotE switches its course's
    // pieces on where its own car, on its own line and at 4:3, begins to see them
    static const float reach_env = getenv("M3_DOME_REACH") ? float(atof(getenv("M3_DOME_REACH"))) : -1.0f;   // debug: 0 the 12 alone
    const float wide = reach_env >= 0 ? reach_env : reach;
    if (wide > 0) {
        const float far = std::sqrt(nd) + wide;
        for (size_t s = 0; s < n; s++) {
            const float dx = cams[s * 3] - cam[0], dy = cams[s * 3 + 1] - cam[1], dz = cams[s * 3 + 2] - cam[2];
            if (dx * dx + dy * dy + dz * dz >= far * far) continue;
            const uint64_t* b = &bits[s * words];
            for (uint32_t w = 0; w < words; w++) u[w] |= b[w];
        }
    }
    this->nearest = nearest;
    for (uint32_t w = 0; w < words; w++)
        for (uint64_t m = u[w]; m; m &= m - 1) {
            uint32_t i = w * 64 + uint32_t(__builtin_ctzll(m));
            if (!moving[i]) out.push_back(i);
        }
    const bool objs = obj_first.size() == n + 1;
    thread_local std::vector<uint8_t> ring_seen;   // rings with an instance in the union
    ring_seen.assign(rings.size(), 0);
    if (objs) {   // still objects of the nearest samples, each once
        thread_local std::vector<uint8_t> mark;
        mark.assign(sections.size() - course_sections, 0);
        for (int k = 0; k < have; k++) {
            const size_t s = best[k].second;
            for (uint32_t j = obj_first[s]; j < obj_first[s + 1]; j++) {
                const uint32_t i = uint32_t(course_sections) + obj_ids[j];
                if (!moving[i] && !mark[obj_ids[j]] && !hidden(i)) { mark[obj_ids[j]] = 1; out.push_back(i); }
                else if (moving[i] == 2) ring_seen[ring_of[i]] = 1;
            }
        }
    }
    // moving things: the playhead's frame, as BotE drew it
    auto near = [&](int64_t s) {
        const float* c = &cams[size_t(s) * 3];
        float d = (c[0] - cam[0]) * (c[0] - cam[0]) + (c[1] - cam[1]) * (c[1] - cam[1]) + (c[2] - cam[2]) * (c[2] - cam[2]);
        return d < PLAY_NEAR * PLAY_NEAR;
    };
    auto dist2 = [&](int64_t s) {
        const float* c = &cams[size_t(s) * 3];
        return (c[0] - cam[0]) * (c[0] - cam[0]) + (c[1] - cam[1]) * (c[1] - cam[1]) + (c[2] - cam[2]) * (c[2] - cam[2]);
    };
    auto nearest_all = [&](float& bd) {   // the nearest sample with PLAY_ROOM after it (not the end of the recording: the finish line is near the start)
        int64_t p = nearest;
        bd = INFINITY;
        for (size_t i = 1; i + PLAY_ROOM < n; i++)   // (not sample 0: PLAY_FIRST)
            if (const float d = dist2(int64_t(i)); d < bd) { bd = d; p = int64_t(i); }
        return p;
    };
    const bool on = play >= 0 && play + 1 < int64_t(n) && near(play + 1);
    if (on) {
        play++;
        // kept with our place: Daytona's car is not as fast as the recorded
        // one, so a playhead stepping one frame a frame fell up to PLAY_NEAR
        // behind (or ahead), and things the game switches on by place (Scud
        // MEDIUM's temple flames) came on that late (TECHNICAL 15)
        if (dist2(play) > PLAY_SYNC * PLAY_SYNC) {
            const int64_t lo = std::max<int64_t>(1, play - PLAY_BACK), hi = std::min<int64_t>(int64_t(n) - 1, play + PLAY_AHEAD);
            float bd = dist2(play);
            for (int64_t s = lo; s <= hi; s++)
                if (const float d = dist2(s); d < bd) { bd = d; play = s; }
            // none close in this lap of the recording: it went another way (MEDIUM's
            // second pass into the pit lane, Scud's pit state then: other flames lit,
            // bug 10); a close sample of another lap instead (none: we are off every
            // recorded line, and this lap's goes on)
            if (bd > PLAY_FAR * PLAY_FAR) {
                float ad;
                const int64_t p = nearest_all(ad);
                if (ad < PLAY_FAR * PLAY_FAR) play = p;
            }
        }
    } else {
        float ad;
        play = nearest_all(ad);
    }
    const size_t still = out.size();
    const uint64_t* b = &bits[size_t(play) * words];
    for (uint32_t w = 0; w < words; w++)
        for (uint64_t m = b[w]; m; m &= m - 1) {
            uint32_t i = w * 64 + uint32_t(__builtin_ctzll(m));
            if (moving[i] == 1 && !hidden(i)) out.push_back(i);   // (2: a ring's, below)
        }
    if (objs)
        for (uint32_t j = obj_first[size_t(play)]; j < obj_first[size_t(play) + 1]; j++) {
            const uint32_t i = uint32_t(course_sections) + obj_ids[j];
            if (moving[i] == 1 && !hidden(i)) out.push_back(i);
        }
    // the waterfalls' rings: seen where the union has one of their frames, one
    // frame on a picture by our own clock (the playhead goes at our car's speed,
    // by jumps on a line far from the recorded: the water skipped and stood)
    ring_clock++;
    for (size_t k = 0; k < rings.size(); k++) {
        const auto& r = rings[k];
        bool seen = ring_seen[k];
        if (r[0] < course_sections)
            for (uint32_t i : r) seen = seen || (u[i / 64] >> (i % 64) & 1);
        const uint32_t i = r[ring_clock % r.size()];
        if (seen && !hidden(i)) out.push_back(i);
        if (print && seen) fprintf(stderr, "dome: ring %06x frame %zu\n", sections[r[0]], size_t(ring_clock % r.size()));
    }
    if (print) fprintf(stderr, "dome: playhead %lld (%.1f away)%s, %zu still, %zu moving\n", (long long)play, std::sqrt(dist2(play)), on ? "" : " (to the nearest)", still, out.size() - still);
    static const long print_obj = getenv("M3_PRINT_OBJ_NODE") ? strtol(getenv("M3_PRINT_OBJ_NODE"), nullptr, 16) : -1;   // debug: that node's objects chosen (still / moving), their places
    if (print_obj >= 0) {
        fprintf(stderr, "obj node %lx: camera %.1f %.1f %.1f:", print_obj, cam[0], cam[1], cam[2]);
        for (size_t k = 0; k < out.size(); k++)
            if (out[k] >= course_sections && sections[out[k]] == uint32_t(print_obj))
                fprintf(stderr, " %s(%.0f %.0f %.0f)", moving[out[k]] ? "m" : "s", mats[size_t(out[k]) * 12 + 9], mats[size_t(out[k]) * 12 + 10], mats[size_t(out[k]) * 12 + 11]);
        fprintf(stderr, "\n");
    }
}

// A flipbook frame: an instance drawn in many samples but seldom in two in a
// row (Scud MEDIUM's and BotE's waterfalls: a ring of nodes, each a step
// lower, one drawn a frame). Still, the nearest samples' union drew the whole
// ring at once: the water stacked opaque and stopped falling (TECHNICAL 15).
// Moving instead, so the playhead's sample draws one frame at a time.
static bool flipbook(uint32_t drawn, uint32_t runs) {
    static const bool off = getenv("M3_NO_FLIPBOOK") != nullptr;   // debug: the rule off (compare)
    return !off && drawn >= 8 && runs * 3 > drawn * 2;   // runs average under 1.5 samples
}

// The recording's holes in the flipbooks. The dome's two-tier waterfall on
// the left early in the lap (nodes 0xBF712-0xBFF8C) is a ring of frames, one
// or two drawn a sample, each coming round every 16; but the recording has
// short holes where BotE drew less of its course and its ring stood still
// (samples 822-828 and 2324-2330, the same place on recorded laps 2 and 3:
// x -135, z 205-217, just before the waterfall clears the rock; the ring 7
// behind after them). The playhead's one sample there had no water: the
// waterfall went out for a moment as we drove past, on every lap once the
// playhead followed those laps of the recording rather than the first (the
// maintainer, 2026-12-10; TECHNICAL 15 "The waterfall goes out"). The still
// sections missing there do not show: the nearest samples' union draws them.
// A sample with no flipbook frame at all whose neighbours have some within
// FILL_HOLE samples on both sides takes the frames of the sample one turn of
// the ring before it (the commonest gap between one frame's samples): the
// water flows on through the hole. Flipbooks in different places are grouped
// by place (flipbook_groups) and filled each on its own.
// at: the samples of each frame of one group (in the pack's sample order);
// n: samples. Returns (hole sample, sample to copy the group's frames from).
static std::vector<std::pair<uint32_t, uint32_t>> flipbook_holes(const std::vector<const std::vector<uint32_t>*>& at, uint32_t n) {
    static const bool off = getenv("M3_NO_FLIPBOOK_FILL") != nullptr;   // debug: the holes left (compare)
    constexpr uint32_t FILL_HOLE = 12;
    std::vector<std::pair<uint32_t, uint32_t>> out;
    if (off) return out;
    std::unordered_map<uint32_t, uint32_t> count;
    uint32_t period = 0, best = 0;
    std::vector<uint8_t> on(n, 0);
    for (const auto* v : at)
        for (size_t k = 0; k < v->size(); k++) {
            on[(*v)[k]] = 1;
            if (k && ++count[(*v)[k] - (*v)[k - 1]] > best) { best = count[(*v)[k] - (*v)[k - 1]]; period = (*v)[k] - (*v)[k - 1]; }
        }
    // a ring drawn about one frame a sample while in view (the waterfall: 16
    // frames, period 16); not a thing drawn a few samples a turn (the
    // spinning wheel: 23 instances, period 120, its gaps its own)
    if (period < 2 || best < 8 || period > 2 * at.size()) return out;
    for (uint32_t s = 1; s < n; s++) {
        if (on[s] || !on[s - 1]) continue;   // a hole starts at s
        uint32_t e = s;
        while (e < n && !on[e]) e++;
        if (e < n && e - s <= FILL_HOLE && e - s < period && s >= period)
            for (uint32_t g = s; g < e; g++) out.push_back({g, g - period});
        if (getenv("M3_PRINT_FLIPBOOK") && e < n && e - s <= FILL_HOLE && e - s < period && s >= period) fprintf(stderr, "dome: flipbook hole %u-%u (period %u, %zu frames)\n", s, e - 1, period, at.size());
        s = e;
    }
    return out;
}

// flipbook frames grouped by place: an instance within FLIPBOOK_NEAR units of
// a group's first joins it. place(i): the instance's translation (3 floats)
static std::vector<std::vector<uint32_t>> flipbook_groups(const std::vector<uint32_t>& ids, const std::function<const float*(uint32_t)>& place) {
    constexpr float FLIPBOOK_NEAR = 40.0f;
    std::vector<std::vector<uint32_t>> groups;
    for (uint32_t i : ids) {
        const float* p = place(i);
        bool put = false;
        for (auto& g : groups) {
            const float* q = place(g[0]);
            const float dx = p[0] - q[0], dy = p[1] - q[1], dz = p[2] - q[2];
            if (dx * dx + dy * dy + dz * dz < FLIPBOOK_NEAR * FLIPBOOK_NEAR) { g.push_back(i); put = true; break; }
        }
        if (!put) groups.push_back({i});
    }
    return groups;
}

// Rings by the recording's own clock: Scud's water (9 poses), flags (64) and turning
// signs (128, 256) are poses at one place, pose k drawn in the samples s with
// s % period == k, on every lap of the recording and after every time out of view.
// at: each instance's samples; place(i): its translation. Instances of one place and
// period whose samples keep to one phase each, with every phase there: a ring, in
// the order of the phases (so rings keep step with one another as recorded).
// Others (MEDIUM's flames, a toy's poses) keep no phase: not rings.
std::vector<std::vector<uint32_t>> clock_rings(const std::vector<std::vector<uint32_t>>& at, const std::function<const float*(uint32_t)>& place) {
    constexpr size_t RING_SAMPLES = 8;       // an instance seen in fewer says too little
    constexpr uint32_t RING_MIN = 4, RING_MAX = 512;
    constexpr float RING_NEAR = 0.5f;
    struct Group { uint32_t period; std::vector<std::pair<uint32_t, uint32_t>> poses; };   // (phase, instance)
    std::vector<Group> groups;
    for (uint32_t i = 0; i < at.size(); i++) {
        const auto& v = at[i];
        if (v.size() < RING_SAMPLES) continue;
        std::unordered_map<uint32_t, uint32_t> gaps, phases;
        uint32_t period = 0, best = 0, phase = 0, kept = 0;
        for (size_t k = 1; k < v.size(); k++) {
            const uint32_t g = v[k] - v[k - 1], c = ++gaps[g];
            if (c > best || (c == best && g < period)) { best = c; period = g; }
        }
        if (period < RING_MIN || period > RING_MAX) continue;
        for (uint32_t s : v) if (const uint32_t c = ++phases[s % period]; c > kept) { kept = c; phase = s % period; }
        if (size_t(kept) * 20 < v.size() * 19) continue;
        const float* p = place(i);
        Group* to = nullptr;
        for (auto& g : groups) {
            const float* q = place(g.poses[0].second);
            const float dx = p[0] - q[0], dy = p[1] - q[1], dz = p[2] - q[2];
            if (g.period == period && dx * dx + dy * dy + dz * dz < RING_NEAR * RING_NEAR) { to = &g; break; }
        }
        if (!to) { groups.push_back({period, {}}); to = &groups.back(); }
        to->poses.push_back({phase, i});
    }
    std::vector<std::vector<uint32_t>> out;
    for (auto& g : groups) {
        std::sort(g.poses.begin(), g.poses.end());
        bool whole = g.poses.size() == g.period;   // each phase once
        for (uint32_t k = 0; whole && k < g.period; k++) whole = g.poses[k].first == k;
        if (!whole) continue;
        std::vector<uint32_t> r;
        for (const auto& [phase, i] : g.poses) r.push_back(i);
        out.push_back(std::move(r));
    }
    return out;
}

// Blinking nodes: Scud's LED boards (BEGINNER NIGHT's START board: an unlit
// model and a lit one swapped by one per-frame node, 8 frames each) and its
// airport's glow lights (on and off every ~40 frames). Their runs of samples
// are too long for a flipbook, so they were still, and the nearest samples'
// union drew the lit and unlit boards together in one place: the letters
// broke up in depth fighting (TECHNICAL 15 "The START board"). A node whose
// runs start at one steady period (most gaps between one run's start and the
// next within 2 samples of the commonest gap) blinks: its instances moving,
// so the playhead's sample shows the arcade's own blink.
struct BlinkGaps {
    std::unordered_map<uint32_t, std::vector<uint32_t>> gaps;   // node -> gaps between run starts, all its instances
    std::vector<uint32_t> start;                                 // per instance: its last run's first sample
    explicit BlinkGaps(size_t n) : start(n, UINT32_MAX) {}
    void run(size_t i, uint32_t node, uint32_t s) {   // instance i begins a run at sample s
        if (start[i] != UINT32_MAX) gaps[node].push_back(s - start[i]);
        start[i] = s;
    }
    bool blinks(uint32_t node, uint32_t* period_out = nullptr) const {
        static const bool off = getenv("M3_NO_BLINK") != nullptr;   // debug: the rule off (compare)
        auto it = gaps.find(node);
        if (off || it == gaps.end() || it->second.size() < 16) return false;
        std::unordered_map<uint32_t, uint32_t> count;
        uint32_t period = 0, best = 0;
        for (uint32_t g : it->second)
            if (++count[g] > best) { best = count[g]; period = g; }
        if (period < 8 || period > 80) return false;   // (the sea's sections, every 4-5: an animation not studied, left as it was)
        uint32_t near = 0, within = 0;   // gaps of about one period / gaps under four (longer: out of view a while)
        for (uint32_t g : it->second) {
            near += g + 2 >= period && g <= period + 2;
            within += g <= period * 4;
        }
        if (period_out) *period_out = period;
        return near >= 16 && near * 10 >= within * 6;
    }
};

void DomePack::find_moving() {
    static const bool print_flipbook = getenv("M3_PRINT_FLIPBOOK") != nullptr;   // debug: how many
    // a node with more than 20 instances, each drawn on average in fewer than
    // 12 frames (birds: 1; the spinning wheel: 4; the roof's rings of 24
    // copies: still, drawn for hundreds of frames each)
    std::unordered_map<uint32_t, std::pair<uint32_t, uint64_t>> by_node;   // node -> instances, frames drawn
    std::vector<uint32_t> drawn(sections.size(), 0), runs(sections.size(), 0), last(sections.size(), UINT32_MAX);
    BlinkGaps blink(sections.size());
    for (size_t s = 0; s < samples(); s++)
        for (uint32_t w = 0; w < words; w++)
            for (uint64_t m = bits[s * words + w]; m; m &= m - 1) {
                const uint32_t i = w * 64 + uint32_t(__builtin_ctzll(m));
                drawn[i]++;
                if (last[i] + 1 != s) runs[i]++, blink.run(i, sections[i], uint32_t(s));   // a new run of samples in a row
                last[i] = uint32_t(s);
            }
    for (size_t i = 0; i < sections.size(); i++) {
        auto& e = by_node[sections[i]];
        e.first++;
        e.second += drawn[i];
    }
    moving.assign(sections.size(), 0);
    for (size_t i = 0; i < sections.size(); i++) {
        const auto& e = by_node[sections[i]];
        moving[i] = (e.first > 20 && e.second < uint64_t(e.first) * 12) || flipbook(drawn[i], runs[i]) || blink.blinks(sections[i]);
    }
    // Always drawn once first drawn: part of the whole course, so of the samples
    // before too. BotE leaves out the roof's 24 white panels (node 0xBE560) under its
    // rolling start's camera (samples 0-187 of 4410), then draws them in every one:
    // where those were the nearest samples, the roof went bare in the corner after
    // the waterfalls (the maintainer's dumps, 2026-12-22; TECHNICAL 12 "The roof's panels")
    static const bool no_early = getenv("M3_NO_EARLY_FILL") != nullptr;   // debug: left out (compare)
    size_t early = 0;
    std::map<std::pair<uint32_t, size_t>, uint32_t> early_from;   // copies of the node, first sample -> sections
    for (size_t i = 0; i < sections.size() && !no_early; i++) {
        if (moving[i] || runs[i] != 1 || last[i] + 1 != samples() || drawn[i] == samples() || size_t(drawn[i]) * 2 < samples()) continue;
        for (size_t s = 0; s < samples() - drawn[i]; s++) bits[s * words + i / 64] |= 1ull << (i % 64);
        early++;
        early_from[{by_node[sections[i]].first, samples() - drawn[i]}]++;
    }
    // Those 24 panels are the roof closed: under the rolling start BotE closes it, 63 nodes
    // of 24 panels one after the other, 3 samples each, up to the sample the closed ones begin at.
    // With the closed roof put in there they are left out: the playhead, come among
    // those samples in the same corner, closed the roof again over the closed one
    // (TECHNICAL 12 "The roof closing over the closed roof")
    size_t closing = 0;
    for (const auto& [e, n] : early_from) {
        const auto& [copies, from] = e;
        if (n != copies || copies <= 20) continue;   // the whole node, and as many copies as moving nodes have (runs: 0 when drawn from sample 0)
        for (size_t i = 0; i < sections.size(); i++) {
            if (moving[i] != 1 || runs[i] > 1 || last[i] >= from || by_node[sections[i]].first != copies) continue;
            for (size_t s = 0; s < from; s++) bits[s * words + i / 64] &= ~(1ull << (i % 64));
            closing++;
        }
    }
    if (print_flipbook && closing) fprintf(stderr, "dome: moving sections before those, left out: %zu\n", closing);
    if (print_flipbook && early) fprintf(stderr, "dome: sections drawn from some sample to the end, put in those before too: %zu\n", early);
    size_t filled = 0;   // flipbook samples filled (flipbook_holes)
    if (fill_flipbook_holes) {
        std::vector<std::vector<uint32_t>> at(sections.size());
        for (size_t s = 0; s < samples(); s++)
            for (uint32_t w = 0; w < words; w++)
                for (uint64_t m = bits[s * words + w]; m; m &= m - 1) {
                    const uint32_t i = w * 64 + uint32_t(__builtin_ctzll(m));
                    if (flipbook(drawn[i], runs[i])) at[i].push_back(uint32_t(s));
                }
        std::vector<uint32_t> ids;
        for (size_t i = 0; i < sections.size(); i++) if (!at[i].empty()) ids.push_back(uint32_t(i));
        for (const auto& g : flipbook_groups(ids, [&](uint32_t i) { return &mats[size_t(i) * 12 + 9]; })) {
            std::vector<const std::vector<uint32_t>*> ga;
            for (uint32_t i : g) ga.push_back(&at[i]);
            for (const auto& [h, from] : flipbook_holes(ga, uint32_t(samples()))) {
                for (uint32_t i : g)
                    if (bits[size_t(from) * words + i / 64] >> (i % 64) & 1) bits[size_t(h) * words + i / 64] |= 1ull << (i % 64);
                filled++;
            }
        }
        // the rings themselves, their frames in the order drawn (the frame most
        // often drawn in the sample after): all of a group of the course's, once round
        rings.clear();
        static const bool no_rings = getenv("M3_NO_RINGS") != nullptr;   // debug: by the playhead, as before (compare)
        if (!no_rings)
            for (const auto& g : flipbook_groups(ids, [&](uint32_t i) { return &mats[size_t(i) * 12 + 9]; })) {
                if (g.size() < 4) continue;
                std::vector<int> at_sample(samples(), -1);   // the group's frame drawn there
                for (size_t k = 0; k < g.size(); k++) for (uint32_t s : at[g[k]]) at_sample[s] = int(k);
                std::vector<std::vector<uint32_t>> next(g.size(), std::vector<uint32_t>(g.size(), 0));
                for (size_t s = 0; s + 1 < samples(); s++)
                    if (at_sample[s] >= 0 && at_sample[s + 1] >= 0) next[size_t(at_sample[s])][size_t(at_sample[s + 1])]++;
                std::vector<uint8_t> used(g.size(), 0);
                std::vector<uint32_t> r;
                size_t k = 0;
                while (!used[k]) {
                    used[k] = 1;
                    r.push_back(g[k]);
                    const auto most = std::max_element(next[k].begin(), next[k].end());
                    if (!*most) break;
                    k = size_t(most - next[k].begin());
                }
                if (r.size() != g.size() || k != 0) continue;   // not a ring (the spinning wheel): by the playhead
                for (uint32_t i : r) moving[i] = 2;
                rings.push_back(std::move(r));
            }
        if (print_flipbook) fprintf(stderr, "dome: rings by our own clock: %zu\n", rings.size());
    }
    // the objects after the course's sections, moving or still as the pack
    // says (make_scenery_pack), or flipbook frames
    course_sections = sections.size();
    std::vector<uint32_t> obj_drawn(obj_nodes.size(), 0), obj_runs(obj_nodes.size(), 0), obj_last(obj_nodes.size(), UINT32_MAX);
    BlinkGaps obj_blink(obj_nodes.size());
    if (obj_first.size() == samples() + 1)
        for (size_t s = 0; s < samples(); s++)
            for (uint32_t j = obj_first[s]; j < obj_first[s + 1]; j++) {
                const uint32_t i = obj_ids[j];
                if (i >= obj_nodes.size()) continue;
                obj_drawn[i]++;
                if (obj_last[i] + 1 != s) obj_runs[i]++, obj_blink.run(i, obj_nodes[i], uint32_t(s));
                obj_last[i] = uint32_t(s);
            }
    if (print_flipbook) fprintf(stderr, "dome: flipbook holes filled: %zu samples\n", filled);
    if (print_flipbook) {
        size_t a = 0, b = 0;
        for (size_t i = 0; i < course_sections; i++) a += flipbook(drawn[i], runs[i]);
        for (size_t i = 0; i < obj_nodes.size(); i++) b += flipbook(obj_drawn[i], obj_runs[i]);
        fprintf(stderr, "dome: flipbook frames: %zu sections, %zu objects\n", a, b);
        for (size_t i = 0; i < obj_nodes.size(); i++)
            if (flipbook(obj_drawn[i], obj_runs[i])) fprintf(stderr, "flipbook object %06x drawn %u runs %u\n", obj_nodes[i], obj_drawn[i], obj_runs[i]);
    }
    if (print_flipbook) {   // blinking nodes (still otherwise), by instances
        std::map<std::pair<int, uint32_t>, uint32_t> n;
        for (size_t i = 0; i < course_sections; i++)
            if (blink.blinks(sections[i]) && !flipbook(drawn[i], runs[i])) n[{0, sections[i]}]++;
        for (size_t i = 0; i < obj_nodes.size(); i++)
            if (obj_blink.blinks(obj_nodes[i]) && !obj_moving[i] && !flipbook(obj_drawn[i], obj_runs[i])) n[{1, obj_nodes[i]}]++;
        for (const auto& [k, c] : n) {
            uint32_t period = 0;
            (k.first ? obj_blink : blink).blinks(k.second, &period);
            fprintf(stderr, "blinking %s %06x: %u instances, every %u samples\n", k.first ? "object" : "section", k.second, c, period);
        }
    }
    if (getenv("M3_PRINT_BOARD"))   // debug (bug 24): the LED board's models (Scud's table of 32 from 0x37A06, 10 words each): instances, samples drawn, place
        for (size_t i = 0; i < obj_nodes.size(); i++)
            if (obj_nodes[i] >= BOARD_NODE && obj_nodes[i] <= BOARD_NODE + 31 * BOARD_STEP) {
                const float* m = &obj_mats[i * 12];
                fprintf(stderr, "board obj %zu node %05x (entry %u) drawn %u runs %u at %.2f %.2f %.2f | %.3f %.3f %.3f\n", i, obj_nodes[i], (obj_nodes[i] - 0x37A06) / 10, obj_drawn[i], obj_runs[i], m[9], m[10], m[11], m[0], m[1], m[2]);
            }
    for (size_t i = 0; i < obj_nodes.size(); i++) {
        sections.push_back(obj_nodes[i]);
        mats.insert(mats.end(), &obj_mats[i * 12], &obj_mats[i * 12] + 12);
        moving.push_back(obj_moving[i] || flipbook(obj_drawn[i], obj_runs[i]) || obj_blink.blinks(obj_nodes[i]));
        if (getenv("M3_PRINT_PINS") && obj_nodes[i] == 0x4A518) {   // debug (study)
            const float* m = &obj_mats[i * 12];
            fprintf(stderr, "pin obj %zu moving %d: %.3f %.3f %.3f | %.3f %.3f %.3f | %.3f %.3f %.3f | %.2f %.2f %.2f\n", i, obj_moving[i],
                    m[0], m[1], m[2], m[3], m[4], m[5], m[6], m[7], m[8], m[9], m[10], m[11]);
        }
    }
    static const bool no_rings = getenv("M3_NO_RINGS") != nullptr;   // debug: by the playhead, as before (compare)
    if (!fill_flipbook_holes && !no_rings) {   // Scud's packs (the dome's rings: above)
        std::vector<std::vector<uint32_t>> at(sections.size());
        for (size_t s = 0; s < samples(); s++) {
            for (uint32_t w = 0; w < words; w++)
                for (uint64_t m = bits[s * words + w]; m; m &= m - 1) {
                    const uint32_t i = w * 64 + uint32_t(__builtin_ctzll(m));
                    if (i < course_sections && flipbook(drawn[i], runs[i])) at[i].push_back(uint32_t(s));
                }
            if (obj_first.size() != samples() + 1) continue;
            for (uint32_t j = obj_first[s]; j < obj_first[s + 1]; j++)
                if (const uint32_t o = obj_ids[j]; o < obj_nodes.size() && flipbook(obj_drawn[o], obj_runs[o])) at[course_sections + o].push_back(uint32_t(s));
        }
        rings = clock_rings(at, [&](uint32_t i) { return &mats[size_t(i) * 12 + 9]; });
        ring_of.assign(sections.size(), 0);
        for (size_t k = 0; k < rings.size(); k++)
            for (uint32_t i : rings[k]) { moving[i] = 2; ring_of[i] = uint32_t(k); }
        if (print_flipbook) fprintf(stderr, "dome: rings by the recording's clock: %zu\n", rings.size());
    }
    obj_mats.clear(); obj_mats.shrink_to_fit();
    play = -1;
}

void DomePack::find_board() {
    board_first = 0;
    auto entry = [](uint32_t node) { return node >= BOARD_NODE && (node - BOARD_NODE) % BOARD_STEP == 0 ? int((node - BOARD_NODE) / BOARD_STEP) : -1; };
    int place = -1, tens = -1, ones = -1;   // recorded instances: the board's place (entries 16-20), the tens' (31 or a digit there), the ones' (a digit)
    for (size_t i = course_sections; i < sections.size(); i++) {
        const int e = entry(sections[i]);
        if (e >= 16 && e <= 20 && place < 0) place = int(i);
        else if (e == 31 && tens < 0) tens = int(i);
    }
    for (size_t i = course_sections; i < sections.size() && place >= 0; i++) {   // a digit not at the tens' place is at the ones'
        const int e = entry(sections[i]);
        if (e >= 21 && e <= 30 && (tens < 0 || std::fabs(mats[i * 12 + 9] - mats[size_t(tens) * 12 + 9]) + std::fabs(mats[i * 12 + 11] - mats[size_t(tens) * 12 + 11]) > 0.1f)) { ones = int(i); break; }
    }
    if (place < 0) return;
    board_first = uint32_t(sections.size());
    auto add = [&](int at, int e) {
        sections.push_back(BOARD_NODE + uint32_t(e) * BOARD_STEP);
        mats.insert(mats.end(), &mats[size_t(at) * 12], &mats[size_t(at) * 12] + 12);
        moving.push_back(1);   // never chosen by place (nor in the samples' bits or objects)
        if (!vlight_first.empty()) vlight_first.push_back(vlight_first.back());   // no baked light
        return uint32_t(sections.size() - 1);
    };
    for (int e = 16; e <= 20; e++) board_msg[e - 16] = add(place, e);
    for (int d = 0; d < 11; d++) {
        if (tens >= 0) board_tens[d] = add(tens, 21 + d);
        if (ones >= 0) board_ones[d] = add(ones, 21 + d);
    }
    if (getenv("M3_PRINT_BOARD")) fprintf(stderr, "board: place %d tens %d ones %d, instances from %u\n", place, tens, ones, board_first);
}

void DomePack::board_now(std::vector<uint32_t>& out, int done, int total, uint64_t frame) const {
    if (!board_first || done < 0 || total <= 0) return;
    bool seen = false;
    size_t k = 0;
    for (uint32_t i : out) {
        const uint32_t node = sections[i];
        const bool piece = i >= course_sections && node >= BOARD_NODE + 16 * BOARD_STEP && node <= BOARD_NODE + 31 * BOARD_STEP && (node - BOARD_NODE) % BOARD_STEP == 0;
        if (piece) seen = true; else out[k++] = i;
    }
    out.resize(k);
    if (!seen) return;   // the board not in the recording's view here
    if ((frame >> 3) & 1) { out.push_back(board_msg[0]); return; }   // dark
    // Scud's choice (its 0x36020): no lap done START, all GOAL, all but one
    // FINAL LAP, else the laps to go in two digits (a blank tens) and LAPS TO GO
    if (done == 0) out.push_back(board_msg[1]);
    else if (done >= total) out.push_back(board_msg[4]);
    else if (done == total - 1) out.push_back(board_msg[3]);
    else {
        const int n = total - done;
        out.push_back(board_msg[2]);
        if (board_tens[0]) out.push_back(board_tens[n >= 10 ? (n / 10) % 10 : 10]);
        if (board_ones[0]) out.push_back(board_ones[n % 10]);
    }
}

bool draw_sky(const DomePack& pack, int sky_x, const Scene& scene, uint32_t* below, int width) {
    if (pack.sky_art.size() != 512 * 384 || sky_x < 0) return false;
    const int xoff = (width - 496) / 2;   // screen column 0 of the arcade's picture
    const SceneViewport* main = nullptr;   // the one with the most drawn
    for (const SceneViewport& v : scene.viewports) if (!main || v.opaque_count > main->opaque_count) main = &v;
    const int y0 = main ? std::clamp(int(std::lround(main->y)), 0, 384) : 0, y1 = main ? std::clamp(int(std::lround(main->y + main->h)), y0, 384) : 384;
    for (int y = y0; y < y1; y++) {
        const uint32_t* src = &pack.sky_art[size_t(y) * 512];
        uint32_t* dst = below + size_t(y) * width;
        for (int x = 0; x < width; x++) dst[x] = src[(sky_x + x - xoff) & 511];
    }
    return true;
}

bool DomePack::save(const std::string& path) const {
    std::string tmp = path + ".tmp";
    FILE* f = fopen(tmp.c_str(), "wb");
    if (!f) return false;
    bool ok = fwrite(&MAGIC, 4, 1, f) == 1 && fwrite(&VERSION, 4, 1, f) == 1 && fwrite(&words, 4, 1, f) == 1 &&
              fwrite(&mem.step, 4, 1, f) == 1 && put(f, mem.culling_ram) && put(f, mem.polygon_ram) && put(f, mem.texture_ram[0]) && put(f, mem.texture_ram[1]) &&
              put(f, sections) && put(f, mats) && put(f, cams) && put(f, bits) && put(f, lights) &&
              put(f, obj_nodes) && put(f, obj_mats) && put(f, obj_first) && put(f, obj_ids) && put(f, obj_moving) && put(f, hud_art) &&
              put(f, track_first) && put(f, track_nodes) && put(f, track_mats) &&
              put(f, toy_first) && put(f, toy_nodes) && put(f, toy_mats) && put(f, toy_kinds) && put(f, probes) && put(f, vlight) && put(f, vlight_first) && put(f, sky_art) && put(f, toy_cycle) && put(f, toy_cam) && put(f, hit_art);
    ok = fclose(f) == 0 && ok;
    if (ok) ok = plat::replace_file(tmp, path);
    else remove(tmp.c_str());
    return ok;
}

bool DomePack::current(const std::string& path) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    uint32_t magic = 0, version = 0;
    const bool ok = fread(&magic, 4, 1, f) == 1 && magic == MAGIC && fread(&version, 4, 1, f) == 1 && version == VERSION;
    fclose(f);
    return ok;
}

bool DomePack::load(const std::string& path, const std::string& vrom_path, std::string& err) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) { err = path + ": none"; return false; }
    uint32_t magic = 0, version = 0;
    bool ok = fread(&magic, 4, 1, f) == 1 && magic == MAGIC && fread(&version, 4, 1, f) == 1 && version == VERSION &&
              fread(&words, 4, 1, f) == 1 && fread(&mem.step, 4, 1, f) == 1 && get(f, mem.culling_ram, 0x100000) && get(f, mem.polygon_ram, 0x100000) &&
              get(f, mem.texture_ram[0], 2048 * 1024) && get(f, mem.texture_ram[1], 2048 * 1024) &&
              get(f, sections, 1 << 20) && get(f, mats, 12ull << 20) && get(f, cams, 3ull << 24) && get(f, bits, 1ull << 28) &&
              get(f, lights, uint64_t(LIGHT) << 24) &&
              get(f, obj_nodes, 1 << 22) && get(f, obj_mats, 12ull << 22) && get(f, obj_first, 1 << 24) && get(f, obj_ids, 1ull << 28) && get(f, obj_moving, 1 << 22) &&
              get(f, hud_art, 1 << 20) && get(f, track_first, 1 << 24) && get(f, track_nodes, 1 << 24) && get(f, track_mats, 12ull << 24) &&
              get(f, toy_first, 1 << 16) && get(f, toy_nodes, 1 << 20) && get(f, toy_mats, 12ull << 20) && get(f, toy_kinds, 256) &&
              get(f, probes, uint64_t(PROBE) << 24) && get(f, vlight, 1ull << 30) && get(f, vlight_first, 1 << 24) && get(f, sky_art, 1 << 20) && get(f, toy_cycle, 256) && get(f, toy_cam, 256 * 3) && get(f, hit_art, 1 << 16);
    fclose(f);
    if (!ok || mem.culling_ram.size() != 0x100000 || mem.texture_ram[0].size() != 2048 * 1024 ||
        mem.texture_ram[1].size() != 2048 * 1024 || bits.size() != samples() * words || sections.size() > size_t(words) * 64 || mats.size() != sections.size() * 12 ||
        lights.size() != samples() * LIGHT || obj_mats.size() != obj_nodes.size() * 12 || obj_moving.size() != obj_nodes.size() ||
        (!obj_first.empty() && (obj_first.size() != samples() + 1 || obj_first.back() != obj_ids.size())) ||
        (!hud_art.empty() && (hud_art.size() < 2 || hud_art.size() != 2 + size_t(hud_art[0]) * hud_art[1] + 64)) ||
        (!sky_art.empty() && sky_art.size() != 512 * 384) ||
        (!hit_art.empty() && hit_art.size() != size_t(HIT_W) * HIT_H + 10 * HIT_DW * HIT_DH) ||
        track_mats.size() != track_nodes.size() * 12 || (!track_first.empty() && track_first.back() != track_nodes.size()) ||
        toy_mats.size() != toy_nodes.size() * 12 || (!toy_first.empty() && toy_first.back() != toy_nodes.size()) ||
        (toy_first.empty() && !toy_nodes.empty()) || (!toy_first.empty() && toy_first.size() != 257) || (!toy_cycle.empty() && toy_cycle.size() != 256) || (!toy_cam.empty() && toy_cam.size() != 256 * 3) ||
        (!probes.empty() && probes.size() != samples() * LANES * PROBE) ||
        (!vlight_first.empty() && (vlight_first.size() != sections.size() + obj_nodes.size() + 1 || size_t(vlight_first.back()) * 8 != vlight.size()))) {
        err = path + ": not a dome pack of this version";
        return false;
    }
    // mapped from the file, as the board's (TECHNICAL 2 "The ROMs mapped from their files"):
    // the game's board and a pack of the same set share its pages
    vrom = std::make_shared<plat::RomFile>();
    if (!vrom->open(vrom_path, 0x4000000)) { err = vrom_path + ": missing or the wrong size"; return false; }
    mem.vrom = reinterpret_cast<const uint32_t*>(vrom->data());
    mem.vrom_words = uint32_t(vrom->size() / 4);
    for (uint32_t id : obj_ids) if (id >= obj_nodes.size()) { err = path + ": a bad object"; return false; }
    find_moving();
    find_track_loop();
    find_probe_grid();
    find_board();
    pack_flames(*this, flames);
    if (const char* ps = getenv("M3_PRINT_SAMPLES")) {   // debug: LO-HI[:STEP] each sample's camera, moving / still objects
        unsigned lo = 0, hi = 0, step = 1;
        sscanf(ps, "%u-%u:%u", &lo, &hi, &step);
        for (size_t s = lo; s <= hi && s < samples(); s += std::max(1u, step)) {
            unsigned mv = 0, st = 0;
            if (obj_first.size() == samples() + 1)
                for (uint32_t j = obj_first[s]; j < obj_first[s + 1]; j++) (moving[course_sections + obj_ids[j]] ? mv : st)++;
            fprintf(stderr, "sample %zu: camera %.1f %.1f %.1f, objects %u moving %u still\n", s, cams[s * 3], cams[s * 3 + 1], cams[s * 3 + 2], mv, st);
        }
    }
    return true;
}

namespace {
uint64_t probe_cell(int x, int z) { return (uint64_t(uint32_t(x)) << 32) | uint32_t(z); }
constexpr float PROBE_CELL = 16.0f;
}

void DomePack::find_probe_grid() {
    probe_grid.clear();
    for (size_t s = 0; s * PROBE < probes.size(); s++) {
        const float* p = &probes[s * PROBE];
        if (p[4] < 0) continue;   // not used (behind a wall)
        probe_grid[probe_cell(int(std::floor(p[0] / PROBE_CELL)), int(std::floor(p[2] / PROBE_CELL)))].push_back(uint32_t(s));
    }
}

bool DomePack::probe_at(const float p[3], float& sun, float& sky) const {
    sun = sky = 1.0f;
    if (probe_grid.empty()) return false;
    // the two nearest probes within 16 units across and 6 in height (a bridge's
    // deck and the road under it are told apart), blended by distance
    const int cx = int(std::floor(p[0] / PROBE_CELL)), cz = int(std::floor(p[2] / PROBE_CELL));
    float d0 = 1e30f, d1 = 1e30f;
    int64_t s0 = -1, s1 = -1;
    for (int a = -1; a <= 1; a++)
        for (int b = -1; b <= 1; b++) {
            auto it = probe_grid.find(probe_cell(cx + a, cz + b));
            if (it == probe_grid.end()) continue;
            for (uint32_t s : it->second) {
                const float* q = &probes[size_t(s) * PROBE];
                const float dy = q[1] - p[1];
                if (std::fabs(dy) > 6.0f) continue;
                const float d = (q[0] - p[0]) * (q[0] - p[0]) + dy * dy + (q[2] - p[2]) * (q[2] - p[2]);
                if (d < d0) { d1 = d0; s1 = s0; d0 = d; s0 = s; }
                else if (d < d1) { d1 = d; s1 = s; }
            }
        }
    if (s0 < 0 || d0 > PROBE_CELL * PROBE_CELL) return false;
    const float* a = &probes[size_t(s0) * PROBE];
    if (s1 < 0) { sun = a[3]; sky = a[4]; return true; }
    const float* b = &probes[size_t(s1) * PROBE];
    const float wa = 1.0f / (std::sqrt(d0) + 0.01f), wb = 1.0f / (std::sqrt(d1) + 0.01f);
    sun = (a[3] * wa + b[3] * wb) / (wa + wb);
    sky = (a[4] * wa + b[4] * wb) / (wa + wb);
    return true;
}

// the loop: a frame in the first third and one in the last third where the
// track's things stand nearest the same places (their centre and count), so
// going round from the one to the other shows no jump
void DomePack::find_track_loop() {
    track_loop[0] = track_loop[1] = 0;
    if (track_first.size() < 4) return;
    const uint32_t n = uint32_t(track_first.size() - 1);
    std::vector<float> c(size_t(n) * 3, 0.0f);
    for (uint32_t t = 0; t < n; t++) {
        const uint32_t a = track_first[t], b = track_first[t + 1];
        for (uint32_t i = a; i < b; i++) for (int j = 0; j < 3; j++) c[t * 3 + j] += track_mats[size_t(i) * 12 + 9 + j] / float(b - a);
    }
    float best = 1e30f;
    for (uint32_t a = 0; a < n / 3; a++)
        for (uint32_t b = n - n / 3; b < n; b++) {
            if (track_first[a + 1] - track_first[a] != track_first[b + 1] - track_first[b]) continue;
            float d = 0;
            for (int j = 0; j < 3; j++) d += (c[a * 3 + j] - c[b * 3 + j]) * (c[a * 3 + j] - c[b * 3 + j]);
            if (d < best) { best = d; track_loop[0] = a; track_loop[1] = b; }
        }
    if (getenv("M3_PRINT_TRACK")) fprintf(stderr, "track: %u frames, loop %u-%u (ends %.1f apart)\n", n, track_loop[0], track_loop[1], std::sqrt(best));   // debug
}

void DomePack::track_at(uint64_t t, std::vector<bowling::Object>& out) const {
    if (track_loop[1] <= track_loop[0]) return;
    const uint32_t f = track_loop[0] + uint32_t(t % (track_loop[1] - track_loop[0]));
    static const bool print = getenv("M3_PRINT_TRACK") != nullptr;   // debug: where they are every 50 frames
    if (print && t % 50 == 0)
        for (uint32_t i = track_first[f]; i < track_first[f + 1]; i++)
            fprintf(stderr, "track t%llu: node %x at %.1f %.1f %.1f\n", (unsigned long long)t, track_nodes[i], track_mats[size_t(i) * 12 + 9], track_mats[size_t(i) * 12 + 10], track_mats[size_t(i) * 12 + 11]);
    for (uint32_t i = track_first[f]; i < track_first[f + 1]; i++) {
        bowling::Object o;
        o.node = track_nodes[i];
        std::memcpy(o.m, &track_mats[size_t(i) * 12], sizeof o.m);
        out.push_back(o);
    }
}

void DomePack::shells_at(const std::vector<float>& shells, std::vector<bowling::Object>& out) const {
    if (toy_first.size() != 257 || toy_first[TOY_SHELL] == toy_first[TOY_SHELL + 1]) return;
    for (size_t i = 0; i + 6 <= shells.size(); i += 6) {
        const float* p = &shells[i];
        const float* v = &shells[i + 3];
        // the car's axes along the velocity (its forward is -z, y up; as a
        // tank's whose turret looks ahead): z = -v, x = up x z, y = z x x
        float z[3] = {-v[0], -v[1], -v[2]};
        const float zl = std::sqrt(z[0] * z[0] + z[1] * z[1] + z[2] * z[2]);
        if (zl < 1e-6f) continue;
        for (float& c : z) c /= zl;
        float x[3] = {z[2], 0, -z[0]};
        const float xl = std::sqrt(x[0] * x[0] + x[2] * x[2]);
        if (xl < 1e-6f) continue;
        x[0] /= xl; x[2] /= xl;
        const float y[3] = {z[1] * x[2] - z[2] * x[1], z[2] * x[0] - z[0] * x[2], z[0] * x[1] - z[1] * x[0]};
        const float w[9] = {x[0], x[1], x[2], y[0], y[1], y[2], z[0], z[1], z[2]};
        for (uint32_t k = toy_first[TOY_SHELL]; k < toy_first[TOY_SHELL + 1]; k++) {
            const float* r = &toy_mats[size_t(k) * 12];
            bowling::Object o;
            o.node = toy_nodes[k];
            for (int a = 0; a < 3; a++)
                for (int c = 0; c < 3; c++) o.m[a * 3 + c] = r[a * 3] * w[c] + r[a * 3 + 1] * w[3 + c] + r[a * 3 + 2] * w[6 + c];
            for (int c = 0; c < 3; c++) o.m[9 + c] = p[c];
            out.push_back(o);
        }
    }
}

// the run (frames from power on, as the study's runs): coin, start, BEGINNER
// and the car taken as offered, then the gas held: three laps scraping the
// walls by frame 7700
ScenerySource bote_dome_source() {
    ScenerySource s;
    s.what = "daytona2: the BEGINNER race";
    s.step = 0x21;
    s.ranges = {{BOTE_COURSE_LO, BOTE_COURSE_HI}};
    s.presses = {{1300, 1305, 0x01}, {1400, 1405, 0x10}, {1500, 1560, 0x10}, {2200, 2260, 0x10}, {2900, 7700, 0, 1, 0xff}};
    s.record_from = 3050; s.snapshot_at = 3400; s.last = 7700;
    return s;
}

// Scud Race Plus (TECHNICAL 14, 15): a coin, start, the course by the wheel's
// position (the gas decides), the car, the transmission and the mission by
// the gas, then the gas held. The course loads at ~2590.
std::function<void(Model3&, uint64_t)> scenery_debug_frame;

ScenerySource scud_course_source(int course) {
    static const uint8_t wheel[5] = {0x80, 0xc0, 0xac, 0xe8, 0x20};   // BD, MEDIUM, BN, EXPERT, SB
    ScenerySource s;
    s.what = "scudplus: the race on course " + std::to_string(course);
    s.step = 0x15;
    // (the sea's range without Scud's pit wheels: they are the crew's, dropped
    // with it as objects near the box, below)
    s.ranges = {{SCUD_COURSE_LO, SCUD_COURSE_HI}, {SCUD_BACKDROP_LO, SCUD_BACKDROP_HI}, {SCUD_SEA_LO, SCUD_PIT_WHEELS_LO}, {SCUD_PIT_WHEELS_HI, SCUD_SEA_HI}};
    // SUPER BEGINNER has no sea: there the sea's range holds the bus (kind 9:
    // body 0x4C43A, wheels 0x4C458-0x4C476, shadow 0x4C480), a toy car, not scenery
    if (course == 4) { s.ranges.resize(2); s.min_sections = 400; }   // (476 sections without the bus's)
    s.presses = {{1300, 1305, 0x01}, {1400, 1405, 0x10}, {1500, 1720, 0, 0, wheel[std::clamp(course, 0, 4)]},
                 {1700, 1710, 0, 1, 0xff}, {1900, 1910, 0, 1, 0xff}, {2100, 2110, 0, 1, 0xff},
                 {2300, 2310, 0, 1, 0xff}, {2500, 9000, 0, 1, 0xff}};
    s.record_from = 2600; s.snapshot_at = 3000; s.last = 9000;
    s.floor_addr = 0x104010; s.floor_value = 600;   // race_timer (frames left): kept above 10 s (no time-out in a longer run)
    // the player's car block, its AI line's base and point offset, the course's
    // e1 (four (pointer, count) pairs) in work RAM (TECHNICAL 14, 15)
    s.objects = true; s.cars = 0x181200; s.car_stride = 0x300; s.ncars = 40;   // Scud races 40 cars (blocks 40+ are zero)
    s.probes = course != 4;   // light along the track (TECHNICAL 5d; not SUPER BEGINNER: a room, no sky anywhere)
    if (const char* n = getenv("M3_OBJ_CARS")) s.ncars = atoi(n);   // debug: more car blocks looked at
    // SUPER BEGINNER: Scud's pin map (sb_pin_map 0x4e700): a 9 x 9 tile lane
    // picture at layer 1 column 1 row 32 (tiles 0x3000-0x3050, 8 bits a
    // pixel), tile 0x3100 put over it for each pin standing (TECHNICAL 15)
    if (course == 4) s.art = {1, 1, 32, 9, 9, 0x3000, 0x3100};
    // SUPER BEGINNER's sky through the room's windows is tile layer 2 (a
    // strip of clouds the game scrolls with the camera's heading), not 3D
    if (course == 4) s.sky_layer = 2;
    // SUPER BEGINNER's rat (8 poses, 0x46454-0x46A12) and the cat chasing it
    // ~30 frames behind (24 poses, 0x46F26-0x482EA): one path round the room
    // on the game's clock, the same whatever the player does (TECHNICAL 15)
    if (course == 4) s.track = {{0x46454, 0x46A13}, {0x46F26, 0x482EB}};
    // SUPER BEGINNER's cars are toys (bus, tank, cars, a bike): kept for
    // Daytona's AI cars (TECHNICAL 15)
    // (the car block's byte +5 is the car's kind: 4 the player's, 8 tank, 0x0a
    // Viper, ...). The gas waits a few seconds so that the cars starting
    // behind the recorded one pass it in view; after the course is covered the
    // car stops (the brake from 9000) for ~30 s so that every car comes round
    // and passes it, the leaders too (cars 36-39, ~100 segments ahead all
    // race: kinds 9, 0x0C, 0x0E). Slowed earlier, the car was rammed and stuck
    if (course == 4) {
        s.toys = true; s.toy_kind = 5; s.specials = true;
        s.presses.back().from = 3000; s.presses.back().until = 9000; s.last = 10800;
        s.presses.push_back({9000, 10800, 0, 2, 0xff});
    }
    s.steer.from = 2600; s.steer.car = 0x181200; s.steer.line = 0xF0; s.steer.point = 0xFC; s.steer.lines = 0x104F2C; s.steer.nlines = 4;
    // through the pit lane on the pass after the first (Scud pits from then on): the ground and scenery
    // seen only from the lane recorded too (the maintainer's report 2026-12-06: MEDIUM's and EXPERT's lanes
    // were drawn blue). The way to the pit-in bar, then, after Scud's stop at its box, the lane to the
    // road (points along the lane past the boxes as scud_graft's walk finds them; TECHNICAL 15)
    switch (course) {
    case 0: s.steer.via_from = 5000; s.steer.via = {{172, 330}, {186, 262}, {184, -59}, {188, -91}, {188, -155}, {188, -219}, {182, -283}, {172, -338}, {160, -375}, {147, -415}}; break;
    case 1: s.steer.via_from = 6000; s.steer.via = {{-63, 340}, {-50, 302}, {-36, 290}, {-28, 281}, {-15, 265}, {62, -100}, {62, -132}, {51, -162}, {31, -188}, {10, -212}, {-1, -243}, {-4, -275}, {-6, -307}, {-64, -350}}; break;
    case 2: s.steer.via_from = 5000; s.steer.via = {{-95, 400}, {-115, 345}, {-134, 290}, {-133, -28}, {-136, -92}, {-134, -124}, {-118, -153}, {-108, -217}, {-100, -248}, {-79, -312}, {-60, -351}}; break;
    case 3: s.steer.via_from = 6400; s.steer.via = {{-351, 30}, {-365, -10}, {-392, -40}, {-396, -349}, {-385, -379}, {-372, -409}, {-354, -435}, {-331, -457}, {-304, -475}, {-274, -486}, {-242, -492}, {-210, -492}, {-146, -465}}; break;
    default: break;   // SUPER BEGINNER: no pit
    }
    // the box Scud gives the recorded car (box 0's stop, TECHNICAL 15 "Scud's
    // pits"): its crew and wheels there are not scenery (bug 19)
    static const float box0[4][2] = {{179.5f, 125.0f}, {57.5f, 84.6f}, {-137.5f, 156.6f}, {-401.0f, -164.5f}};
    if (course >= 0 && course < 4) { s.has_box = true; s.box[0] = box0[course][0]; s.box[1] = box0[course][1]; }
    // MEDIUM and EXPERT start standing just past the line, so their road from the pit fork to the line is
    // first met on the pass that turns into the lane: the run goes on round once more (the timer held) to
    // drive it on the racing line (bug 6: EXPERT's last straight drawn from the lane's samples, ~32 units
    // aside, the street's far end missing, the backdrop's blue under it; TECHNICAL 15)
    if (course == 1) s.last = 12100;
    if (course == 3) s.last = 12200;
    s.presses.back().until = s.last;
    if (getenv("M3_NO_PIT_RUN")) s.steer.via.clear();   // debug: the racing line only (pack version 11's run)
    return s;
}

namespace {
uint32_t bus32(const Model3& b, uint32_t a) {
    const uint8_t* p = nullptr;
    if (a + 4 <= b.ram.size()) p = &b.ram[a];
    else if (a >= 0xFF800000u && a - 0xFF800000u + 4 <= b.crom.size()) p = &b.crom[a - 0xFF800000u];
    return p ? (uint32_t(p[0]) << 24) | (p[1] << 16) | (p[2] << 8) | p[3] : 0;
}
float busf(const Model3& b, uint32_t a) { uint32_t v = bus32(b, a); float f; memcpy(&f, &v, 4); return f; }

// the wheel (analog 0) toward a point of the car's AI line ahead of its own,
// the heading from its motion (as cab603_headless --drive)
struct Steerer {
    float px = 0, pz = 0, hx = 0, hz = 1;
    int via_at = -1;   // the detour's point aimed at (-1 not begun; past the end: done)
    void frame(Model3& b, const ScenerySource::Steer& s, uint64_t f) {
        const float x = busf(b, s.car + 0x1C), z = busf(b, s.car + 0x24);
        const float mx = x - px, mz = z - pz; px = x; pz = z;
        const float moved = std::sqrt(mx * mx + mz * mz);
        if (moved > 0.02f && moved < 20.f) { hx = mx / moved; hz = mz / moved; }
        const uint32_t base = bus32(b, s.car + s.line), idx = (bus32(b, s.car + s.point) & 0xffff) / 0x1C;
        uint32_t count = 0;
        const uint32_t e1 = bus32(b, s.lines);
        for (int l = 0; l < s.nlines && e1; l++) if (bus32(b, e1 + l * 8) == base) { count = bus32(b, e1 + l * 8 + 4); break; }
        if (!base || !count || count > 4096) return;
        const float ahead = 20.f + moved * 25.f;
        float tx = x, tz = z;
        for (uint32_t k = 1; k < 40; k++) {
            const uint32_t pt = base + ((idx + k) % count) * 0x1C;
            tx = busf(b, pt); tz = busf(b, pt + 8);
            if ((tx - x) * (tx - x) + (tz - z) * (tz - z) >= ahead * ahead) break;
        }
        static const float off = getenv("M3_DRIVE_OFFSET") ? float(atof(getenv("M3_DRIVE_OFFSET"))) : 0.f;   // debug: aim off the line
        if (off != 0.f) {
            const uint32_t p0 = base + ((idx + 1) % count) * 0x1C, p1 = base + ((idx + 2) % count) * 0x1C;
            const float lx = busf(b, p1) - busf(b, p0), lz = busf(b, p1 + 8) - busf(b, p0 + 8), ll = std::sqrt(lx * lx + lz * lz);
            if (ll > 0.01f) { tx += -lz / ll * off; tz += lx / ll * off; }
        }
        if (!s.via.empty() && f >= s.via_from && via_at < int(s.via.size())) {
            auto dist = [&](int i) { return std::hypot(s.via[size_t(i)].first - x, s.via[size_t(i)].second - z); };
            if (via_at < 0 && dist(0) < 40.f) via_at = 0;
            if (via_at >= 0) {
                for (int i = via_at + 1; i < int(s.via.size()); i++) if (dist(i) < dist(via_at)) via_at = i;
                auto behind = [&](int i) { return (s.via[size_t(i)].first - x) * hx + (s.via[size_t(i)].second - z) * hz < 0.f; };
                while (via_at < int(s.via.size()) && (dist(via_at) < 10.f || (dist(via_at) < 40.f && behind(via_at)))) via_at++;   // reached or passed
                if (via_at < int(s.via.size())) { tx = s.via[size_t(via_at)].first; tz = s.via[size_t(via_at)].second; }
            }
        }
        float dx = tx - x, dz = tz - z; const float d = std::sqrt(dx * dx + dz * dz);
        if (d > 0.01f) { dx /= d; dz /= d; }
        const float err = std::atan2(hx * dz - hz * dx, hx * dx + hz * dz);
        static const float sign = getenv("M3_STEER_SIGN") ? float(atof(getenv("M3_STEER_SIGN"))) : 1.f;   // debug
        b.inputs.analog[0] = uint8_t(std::clamp(int(0x80 + sign * 160.f * err), 0, 255));
        static const int every = getenv("M3_STEER_EVERY") ? atoi(getenv("M3_STEER_EVERY")) : 0;   // debug: where the car is
        if (every && f % every == 0)
            fprintf(stderr, "steer %llu: (%.1f, %.1f) %.0f km/h point %u/%u err %+.2f wheel %02x via %d\n", (unsigned long long)f, x, z,
                    moved * 60.f * 3.6f, idx, count, err, b.inputs.analog[0], via_at);
    }
};
// a 4x3 row-vector matrix (rows x, y, z, translation) inverted (rotation and scale)
bool inv43(const float* m, float* o) {
    const float a = m[0], b = m[1], c = m[2], d = m[3], e = m[4], f = m[5], g = m[6], h = m[7], i = m[8];
    const float det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
    if (std::fabs(det) < 1e-12f) return false;
    const float k = 1.0f / det;
    o[0] = (e * i - f * h) * k; o[1] = (c * h - b * i) * k; o[2] = (b * f - c * e) * k;
    o[3] = (f * g - d * i) * k; o[4] = (a * i - c * g) * k; o[5] = (c * d - a * f) * k;
    o[6] = (d * h - e * g) * k; o[7] = (b * g - a * h) * k; o[8] = (a * e - b * d) * k;
    for (int j = 0; j < 3; j++) o[9 + j] = -(m[9] * o[j] + m[10] * o[3 + j] + m[11] * o[6 + j]);
    return true;
}
// a x b (row vectors: first a, then b)
void mul43(const float* a, const float* b, float* o) {
    float r[12];
    for (int row = 0; row < 4; row++)
        for (int j = 0; j < 3; j++) {
            float v = a[row * 3] * b[j] + a[row * 3 + 1] * b[3 + j] + a[row * 3 + 2] * b[6 + j];
            if (row == 3) v += b[9 + j];
            r[row * 3 + j] = v;
        }
    memcpy(o, r, sizeof r);
}

// SUPER BEGINNER's toys (TECHNICAL 15): each car's parts (the objects within
// r of it, nearest to no other car) where the camera came nearest to it alone
// (no other car within 2r: a part may lie r from its car's place; failing that,
// within r + 0.5: SB's cars 38 and 39 run side by side), as matrices relative
// to the part at the car's own place (its body or shadow)
struct ToyRecorder {
    static constexpr float NEAR_CAM = 150.0f;
    struct Parts { float cam = 1e30f; std::vector<uint32_t> nodes; std::vector<float> mats; bool strict = false; float eye[3] = {0, 0, 0}; };
    Parts best[256], loose[256], pending[64];   // best by kind (alone within 2r; loose: within r + 0.5); pending by car: the nearest yet, kept once the next frame confirms its parts
    uint8_t kinds[64] = {};
    bool player = false;   // car 0 only (SB's special cars' own runs), else every car but 0
    // nodes [pose_lo, pose_hi) near the car are poses of one model drawn one at
    // a time (SB's cat special: 24 poses, a new one each frame or two): each
    // kept once, relative to the car's reference part; they become kind
    // pose_kind's parts in node order, drawn as a cycle (DomePack::toy_cycle)
    uint32_t pose_lo = 0, pose_hi = 0;
    int pose_kind = -1;
    std::map<uint32_t, std::vector<float>> poses;
    // the player's: its camera in its axes, summed from frame eye_from (Scud's
    // chase camera; the nearest sighting is in the race start's sweep)
    uint64_t eye_from = 3100;
    double eye_sum[3] = {0, 0, 0};
    int eye_n = 0;
    // a sighting replaces the best yet if it has all of the best's parts and
    // more; not if it lacks some and has nothing more; else if it is nearer the
    // camera (seen closest, SB's bus has its rear wheels out of view; TECHNICAL 15)
    static bool better(const Parts& a, const Parts& b) {
        auto has_all = [](const Parts& x, const Parts& y) {   // x has each of y's nodes
            for (uint32_t n : y.nodes) if (std::find(x.nodes.begin(), x.nodes.end(), n) == x.nodes.end()) return false;
            return true;
        };
        if (b.nodes.empty()) return true;
        const bool ab = has_all(a, b), ba = has_all(b, a);
        if (ab && !ba) return true;
        if (ba && !ab) return false;
        return a.cam < b.cam;
    }
    // a node drawn more than once at a car is a trail (dust, skid marks), not a part
    static void drop_repeats(Parts& p) {
        Parts q; q.cam = p.cam; q.strict = p.strict; std::copy(p.eye, p.eye + 3, q.eye);
        for (size_t k = 0; k < p.nodes.size(); k++)
            if (std::count(p.nodes.begin(), p.nodes.end(), p.nodes[k]) == 1) {
                q.nodes.push_back(p.nodes[k]);
                q.mats.insert(q.mats.end(), &p.mats[k * 12], &p.mats[k * 12] + 12);
            }
        p = std::move(q);
    }
    // after START (SB's specials' actions, plan step 5c): the nodes near the
    // car before it (from act_seen), the flame's poses new near the car after
    // it (the rocket), the shell's part (the tank: the program's object 0x77d)
    std::set<uint32_t> act_seen;
    std::vector<uint32_t> hit_art;   // the tank's run: its hit counters' row (DomePack::hit_art)
    std::map<uint32_t, std::vector<float>> flame;
    Parts shell;
    static constexpr float ACT_R = 3.5f;   // the flame sits ~2.3 from the car's place
    void act(const SectionRecord& rec, const float* car, uint64_t f, uint64_t at, uint32_t shell_node) {
        auto d2 = [](const float* a, const float* b) { const float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2]; return x * x + y * y + z * z; };
        if (f < at) {
            for (size_t k = 0; k < rec.obj_nodes.size(); k++) if (d2(&rec.obj_at[k * 3], car) < ACT_R * ACT_R) act_seen.insert(rec.obj_nodes[k]);
            return;
        }
        int ref = -1; float rd = 0.3f * 0.3f;   // the car's body (as frame()'s)
        for (size_t k = 0; k < rec.obj_nodes.size(); k++) {
            if (!rigid(&rec.obj_rel[k * 12])) continue;
            const float d = d2(&rec.obj_rel[k * 12 + 9], car);
            if (d < rd) { rd = d; ref = int(k); }
        }
        float inv[12];
        if (ref < 0 || !inv43(&rec.obj_rel[size_t(ref) * 12], inv)) return;
        for (size_t k = 0; k < rec.obj_nodes.size(); k++) {
            const uint32_t n = rec.obj_nodes[k];
            float l[12];
            if (n == shell_node && shell.nodes.empty() && d2(&rec.obj_at[k * 3], car) < 10 * 10) {   // its turn in the tank's axes, not its place
                mul43(&rec.obj_rel[k * 12], inv, l);
                l[9] = l[10] = l[11] = 0;
                shell.nodes.push_back(n); shell.mats.assign(l, l + 12); shell.cam = 0;
            } else if (shell_node == ~0u && f < at + 40 && !act_seen.count(n) && d2(&rec.obj_at[k * 3], car) < ACT_R * ACT_R && !flame.count(n) && flame.size() < 16) {
                mul43(&rec.obj_rel[k * 12], inv, l);
                flame[n].assign(l, l + 12);
            }
        }
    }
    static bool rigid(const float* m) {   // rows of one length (a scale), square to each other
        auto dot = [&](int a, int b) { return m[a * 3] * m[b * 3] + m[a * 3 + 1] * m[b * 3 + 1] + m[a * 3 + 2] * m[b * 3 + 2]; };
        const float l = dot(0, 0);
        if (l < 1e-6f) return false;
        for (int a = 0; a < 3; a++) {
            if (std::fabs(dot(a, a) / l - 1.0f) > 0.05f) return false;
            for (int b = a + 1; b < 3; b++) if (std::fabs(dot(a, b)) / l > 0.05f) return false;
        }
        return true;
    }
    void frame(const SectionRecord& rec, const float (*car)[3], const uint8_t* kind, int ncars, float r, uint64_t f) {
        for (int c = 0; c < ncars; c++) kinds[c] = kind[c];
        auto d2 = [](const float* a, const float* b) { const float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2]; return x * x + y * y + z * z; };
        std::vector<int> owner(rec.obj_nodes.size(), -1);
        for (size_t k = 0; k < rec.obj_nodes.size(); k++) {
            int bc = -1; float bd = r * r;
            for (int c = 0; c < ncars; c++) { const float d = d2(&rec.obj_at[k * 3], car[c]); if (d < bd) { bd = d; bc = c; } }
            owner[k] = bc;
        }
        for (int c = player ? 0 : 1; c < (player ? 1 : ncars); c++) {
            if (car[c][0] == 0 && car[c][1] == 0 && car[c][2] == 0) continue;
            // this frame's parts: relative to a part that is rigid (not a
            // shadow flattened on the road) and at the car's place (a hopping
            // toy is taken on the ground)
            Parts now;
            int ref = -1; float rd = 0.3f * 0.3f;
            for (size_t k = 0; k < owner.size(); k++) {
                if (owner[k] != c || !rigid(&rec.obj_rel[k * 12])) continue;
                if (rec.obj_nodes[k] >= pose_lo && rec.obj_nodes[k] < pose_hi) continue;   // (a pose is scaled: the cat's 0.075)
                const float d = d2(&rec.obj_rel[k * 12 + 9], car[c]);
                if (d < rd) { rd = d; ref = int(k); }
            }
            float inv[12];
            if (ref >= 0 && inv43(&rec.obj_rel[size_t(ref) * 12], inv)) {
                now.cam = std::sqrt(d2(car[c], rec.cam));
                {   // the camera in the car's axes (the player's specials: where Scud's chase camera sits)
                    float e[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, rec.cam[0], rec.cam[1], rec.cam[2]}, l[12];
                    mul43(e, inv, l);
                    std::copy(l + 9, l + 12, now.eye);
                    if (player && f >= eye_from) { for (int j = 0; j < 3; j++) eye_sum[j] += l[9 + j]; eye_n++; }
                }
                static const bool print_cam = getenv("M3_PRINT_SPECIAL_CAM") != nullptr;   // debug: the camera in the player's car's axes
                if (print_cam && player && f % 100 == 0) {
                    float e[12] = {1, 0, 0, 0, 1, 0, 0, 0, 1, rec.cam[0], rec.cam[1], rec.cam[2]}, l[12];
                    mul43(e, inv, l);
                    fprintf(stderr, "special cam f%llu kind %x: %.2f %.2f %.2f; ref %x:", (unsigned long long)f, kind[c], l[9], l[10], l[11], rec.obj_nodes[size_t(ref)]);
                    for (int i = 0; i < 12; i++) fprintf(stderr, " %.3f", rec.obj_rel[size_t(ref) * 12 + i]);
                    fprintf(stderr, " car %.2f %.2f %.2f cam %.2f %.2f %.2f\n", car[c][0], car[c][1], car[c][2], rec.cam[0], rec.cam[1], rec.cam[2]);
                    for (size_t k = 0; k < owner.size(); k++)
                        if (owner[k] == c && k != size_t(ref)) {
                            fprintf(stderr, "  part %x:", rec.obj_nodes[k]);
                            for (int i = 0; i < 12; i++) fprintf(stderr, " %.3f", rec.obj_rel[k * 12 + i]);
                            fprintf(stderr, "\n");
                        }
                }
                for (size_t k = 0; k < owner.size(); k++) {
                    if (owner[k] != c) continue;
                    float l[12];
                    mul43(&rec.obj_rel[k * 12], inv, l);
                    if (rec.obj_nodes[k] >= pose_lo && rec.obj_nodes[k] < pose_hi) {   // a pose: kept apart, the first seen
                        if (!poses.count(rec.obj_nodes[k])) poses[rec.obj_nodes[k]].assign(l, l + 12);
                        continue;
                    }
                    now.nodes.push_back(rec.obj_nodes[k]);
                    now.mats.insert(now.mats.end(), l, l + 12);
                }
            }
            // the pending frame's parts that stayed where they were (smoke and
            // sparks drift off)
            Parts& p = pending[c];
            if (!p.nodes.empty()) {
                Parts kept; kept.cam = p.cam; kept.strict = p.strict; std::copy(p.eye, p.eye + 3, kept.eye);
                for (size_t k = 0; k < p.nodes.size(); k++)
                    for (size_t j = 0; j < now.nodes.size(); j++)
                        if (now.nodes[j] == p.nodes[k] && d2(&now.mats[j * 12 + 9], &p.mats[k * 12 + 9]) < 0.15f * 0.15f) {
                            kept.nodes.push_back(p.nodes[k]);
                            kept.mats.insert(kept.mats.end(), &p.mats[k * 12], &p.mats[k * 12] + 12);
                            break;
                        }
                static const bool why = getenv("M3_PRINT_TOYS_WHY") != nullptr;
                if (why) {
                    fprintf(stderr, "toy confirm: car %d kind %x kept %zu of %zu:", c, kind[c], kept.nodes.size(), p.nodes.size());
                    for (size_t k = 0; k < p.nodes.size(); k++) fprintf(stderr, " %x(%.2f %.2f %.2f)", p.nodes[k], p.mats[k * 12 + 9], p.mats[k * 12 + 10], p.mats[k * 12 + 11]);
                    fprintf(stderr, " now");
                    for (size_t k = 0; k < now.nodes.size(); k++) fprintf(stderr, " %x(%.2f %.2f %.2f)", now.nodes[k], now.mats[k * 12 + 9], now.mats[k * 12 + 10], now.mats[k * 12 + 11]);
                    fprintf(stderr, "\n");
                }
                drop_repeats(kept);
                if (!kept.nodes.empty() && better(kept, loose[kind[c]])) loose[kind[c]] = kept;
                if (!kept.nodes.empty() && kept.strict && better(kept, best[kind[c]])) best[kind[c]] = std::move(kept);
                p = Parts{};
            }
            static const bool why = getenv("M3_PRINT_TOYS_WHY") != nullptr;   // debug: cars near the camera, what was found
            if (why && std::sqrt(d2(car[c], rec.cam)) < 20.f) {
                int parts = 0; for (int o : owner) parts += o == c;
                fprintf(stderr, "toy why: f%llu car %d kind %x cam %.1f parts %d ref %d:", (unsigned long long)f, c, kind[c], std::sqrt(d2(car[c], rec.cam)), parts, ref);
                for (size_t k = 0; k < owner.size(); k++)
                    if (owner[k] == c) {
                        const float* m = &rec.obj_rel[k * 12];
                        fprintf(stderr, " %x(%.2f %.2f %.2f%s rows %.2f %.2f %.2f)", rec.obj_nodes[k], m[9] - car[c][0], m[10] - car[c][1], m[11] - car[c][2], rigid(m) ? "" : " flat",
                                std::sqrt(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]), std::sqrt(m[3] * m[3] + m[4] * m[4] + m[5] * m[5]), std::sqrt(m[6] * m[6] + m[7] * m[7] + m[8] * m[8]));
                    }
                fprintf(stderr, "\n");
            }
            if (now.nodes.empty() || now.cam > NEAR_CAM) continue;
            float other = 1e30f;   // the nearest other car (squared)
            for (int o = 0; o < ncars; o++) if (o != c) other = std::min(other, d2(car[o], car[c]));
            now.strict = other > 4 * r * r;
            if (other > (r + 0.5f) * (r + 0.5f) && (better(now, loose[kind[c]]) || (now.strict && better(now, best[kind[c]])))) p = std::move(now);
        }
    }
    void finish(DomePack& pack, int ncars) const {
        static const bool print = getenv("M3_PRINT_TOYS") != nullptr;   // debug: each kind's parts
        pack.toy_kinds.assign(kinds, kinds + ncars);
        pack.toy_first.assign(1, 0);
        pack.toy_cycle.assign(256, 0);
        pack.toy_cam.assign(256 * 3, 0.0f);
        Parts posed;   // the poses as parts, in node order (the camera as the kind's other parts saw it)
        for (auto& [n, m] : poses) { posed.nodes.push_back(n); posed.mats.insert(posed.mats.end(), m.begin(), m.end()); }
        if (pose_kind >= 0 && pose_kind < 256) {
            const Parts& o = best[pose_kind].nodes.empty() ? loose[pose_kind] : best[pose_kind];
            posed.cam = o.cam; std::copy(o.eye, o.eye + 3, posed.eye);
        }
        if (pose_kind >= 0 && pose_kind < 256 && !posed.nodes.empty()) pack.toy_cycle[pose_kind] = uint8_t(std::min<size_t>(posed.nodes.size(), 255));
        Parts flamed;   // the rocket's flame, its frames in node order
        for (auto& [n, m] : flame) { flamed.nodes.push_back(n); flamed.mats.insert(flamed.mats.end(), m.begin(), m.end()); }
        if (!flamed.nodes.empty()) pack.toy_cycle[DomePack::TOY_FLAME] = uint8_t(std::min<size_t>(flamed.nodes.size(), 255));
        float shift[256] = {};   // each kind's lengthwise centring (the flame takes the rocket's)
        for (int k = 0; k < 256; k++) {
            const Parts& f = k == DomePack::TOY_FLAME && !flamed.nodes.empty() ? flamed : k == DomePack::TOY_SHELL && !shell.nodes.empty() ? shell
                           : k == pose_kind && !posed.nodes.empty() ? posed : best[k].nodes.empty() ? loose[k] : best[k];
            Parts b;
            b.cam = f.cam;
            std::copy(f.eye, f.eye + 3, b.eye);
            for (size_t i = 0; i < f.nodes.size(); i++) {
                b.nodes.push_back(f.nodes[i]);
                b.mats.insert(b.mats.end(), &f.mats[i * 12], &f.mats[i * 12] + 12);
            }
            // centred lengthwise on its parts (Daytona's car is centred on its
            // place; Scud places the bus by its front axle, the rear one 5.8 behind)
            float lo = 1e30f, hi = -1e30f;
            for (size_t i = 0; i < b.nodes.size(); i++) { lo = std::min(lo, b.mats[i * 12 + 11]); hi = std::max(hi, b.mats[i * 12 + 11]); }
            if (!b.nodes.empty() && std::fabs(lo + hi) > 0.6f) shift[k] = (lo + hi) / 2;
            if (k == DomePack::TOY_FLAME) shift[k] = shift[DomePack::TOY_ROCKET];
            if (k == DomePack::TOY_SHELL) shift[k] = 0;
            if (shift[k] != 0) {
                for (size_t i = 0; i < b.nodes.size(); i++) b.mats[i * 12 + 11] -= shift[k];
                b.eye[2] -= shift[k];
            }
            std::copy(b.eye, b.eye + 3, &pack.toy_cam[size_t(k) * 3]);
            pack.toy_nodes.insert(pack.toy_nodes.end(), b.nodes.begin(), b.nodes.end());
            pack.toy_mats.insert(pack.toy_mats.end(), b.mats.begin(), b.mats.end());
            pack.toy_first.push_back(uint32_t(pack.toy_nodes.size()));
            if (print && !b.nodes.empty()) {
                fprintf(stderr, "toy kind %x (camera %.1f at %.2f %.2f %.2f%s%s; cars", k, b.cam, b.eye[0], b.eye[1], b.eye[2], best[k].nodes.empty() ? ", loose" : "", pack.toy_cycle[k] ? ", poses" : "");
                for (int c = 0; c < ncars; c++) if (kinds[c] == k) fprintf(stderr, " %d", c);
                fprintf(stderr, "):");
                for (size_t i = 0; i < b.nodes.size(); i++)
                    fprintf(stderr, " %x(%.1f %.1f %.1f)", b.nodes[i], b.mats[i * 12 + 9], b.mats[i * 12 + 10], b.mats[i * 12 + 11]);
                fprintf(stderr, "\n");
            }
        }
        if (print) {
            fprintf(stderr, "toy kinds by car:");
            for (int c = 0; c < ncars; c++) fprintf(stderr, " %x", kinds[c]);
            fprintf(stderr, "\n");
        }
    }
};

// the source's presses, steering and timer floor for frame f (before it runs)
void drive_inputs(Model3& b, const ScenerySource& src, Steerer& steerer, uint64_t f, uint32_t last) {
    Inputs idle;
    b.inputs.in0 = idle.in0;
    b.inputs.in2 = idle.in2;
    for (int i = 0; i < 3; i++) b.inputs.analog[i] = idle.analog[i];
    for (auto& h : src.presses)
        if (f >= h.from && (f <= h.until || (h.until >= src.last && last > src.last))) {   // (a press held to the end: held to a longer run's)
            b.inputs.in0 &= uint8_t(~h.in0_low);
            if (h.analog >= 0) b.inputs.analog[h.analog] = h.value;
        }
    if (src.steer.from && f >= src.steer.from) steerer.frame(b, src.steer, f);
    if (src.floor_addr && f >= src.record_from && src.floor_addr + 4 <= b.ram.size()) {
        uint8_t* w = &b.ram[src.floor_addr];
        const uint32_t v = (uint32_t(w[0]) << 24) | (w[1] << 16) | (w[2] << 8) | w[3];
        if (v < src.floor_value) for (int k = 0; k < 4; k++) w[k] = uint8_t(src.floor_value >> (24 - 8 * k));
    }
}

// SUPER BEGINNER's special cars (TECHNICAL 15 "SB's special cars recorded"):
// Scud's SB race again with START held at the car pick, the wheel on the
// card that gives special k (the car block's +5: 0 bus, 1 cat, 2 tank, 3
// rocket); the player's own car (car 0) recorded as kind k. Short: its parts
// are seen from the chase camera all the time.
constexpr uint64_t SPECIAL_ACT = 3700;
// the tank's hit counters' row (DomePack::hit_art), once Scud shows it: tile
// layer 0, columns 17-44 of rows 43-46: three groups 10 columns apart, each an
// icon (3 x 3 tiles: rocket car 0x2350.., tank 0x2360.., bus 0x2330..), a
// space, two digits (2 x 3 tiles each: tiles 0x160 + 3 d + row, the right
// half with bit 15) and under them "10 X", "5 X", "1 X" (ASCII tiles)
void hit_row(const Model3& b, std::vector<uint32_t>& out) {
    constexpr int C = DomePack::HIT_COL, R = DomePack::HIT_ROW, W = DomePack::HIT_W, DW = DomePack::HIT_DW, DH = DomePack::HIT_DH;
    auto word = [&](int c, int r) {
        const int i = r * 64 + c;
        const uint8_t* p = b.tile_ram.data() + (i & ~1) * 2;   // layer 0
        const uint32_t w = uint32_t(p[0]) | p[1] << 8 | p[2] << 16 | uint32_t(p[3]) << 24;
        return (i & 1) ? uint16_t(w) : uint16_t(w >> 16);
    };
    if (word(C, R) != 0x2350 || word(C + 10, R) != 0x2360 || word(C + 20, R) != 0x2330) return;
    out.assign(size_t(W) * DomePack::HIT_H + 10 * DW * DH, 0);
    uint32_t px[64];
    auto put = [&](uint16_t t, uint32_t* dst, int stride) {
        TileGen::tile_rgba(b, 0, t, px);
        for (int y = 0; y < 8; y++) memcpy(dst + y * stride, px + y * 8, 32);
    };
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 28; c++) {
            const int g = c % 10;
            if (r < 3 && g >= 4 && g < 8) continue;   // a counter's cell: drawn from the digits
            const uint16_t t = word(C + c, R + r);
            if (t != 0x0020) put(t, &out[size_t(r * 8) * W + c * 8], W);   // (0x20: the space)
        }
    for (int d = 0; d < 10; d++)
        for (int r = 0; r < 3; r++)
            for (int h = 0; h < 2; h++)
                put(uint16_t((0x160 + 3 * d + r) | (h ? 0x8000 : 0)), &out[size_t(W) * DomePack::HIT_H + size_t(d) * DW * DH + r * 8 * DW + h * 8], DW);
}
ScenerySource scud_special_source(int k) {
    static const uint8_t card[4] = {0x60, 0xc0, 0xa0, 0xe0};   // the wheel on 911, VIPER, F40, McLaren
    ScenerySource s = scud_course_source(4);
    s.what = "scudplus: SUPER BEGINNER's special car " + std::to_string(k);
    s.specials = false;
    s.presses = {{1300, 1305, 0x01}, {1400, 1405, 0x10}, {1500, 1720, 0, 0, 0x20},
                 {1700, 1710, 0, 1, 0xff}, {1900, 1910, 0, 1, 0xff},
                 {1950, 2115, 0, 0, card[k & 3]}, {2050, 2115, 0x10}, {2100, 2110, 0, 1, 0xff},
                 {2300, 2310, 0, 1, 0xff}, {2500, 3900, 0, 1, 0xff}};
    s.last = 3700;
    // the tank and the rocket: START pressed after the car is recorded (the
    // shell fired, the boost's flame: SPECIAL_ACT on)
    if (k == 2 || k == 3) { s.presses.push_back({SPECIAL_ACT, SPECIAL_ACT + 5, 0x10}); s.last = SPECIAL_ACT + 200; }
    return s;
}
// that run on the data's game (its own board); false if the car was not the special asked for
bool record_special(const std::string& data, int k, ToyRecorder& toys, Real3D* mem, std::string& err) {
    const ScenerySource src = scud_special_source(k);
    auto board = std::make_unique<Model3>();
    d2_attach(*board);   // Cab603's hooks (d2_board.h)
    if (!board->load(data, err)) return false;
    board->sound_enabled = false;
    board->rtc.fixed = PACK_CLOCK;
    board->power_on();
    board->enable_recompiler();
    if (!board->single_if_new(err)) return false;
    SectionRecord rec;
    rec.ranges = src.ranges;
    rec.objects = true;
    Steerer steerer;
    toys.player = true;
    if (k == 1) { toys.pose_lo = 0x46F26; toys.pose_hi = 0x482EB; toys.pose_kind = 1; }   // the cat: the room cat's 24 running poses (sb_cat_poses)
    const int ncars = std::min(src.ncars, 64);
    for (uint64_t f = 0; f < src.last; f++) {
        drive_inputs(*board, src, steerer, f, src.last);
        board->run_frame();
        if (scenery_debug_frame && getenv("M3_SPECIAL_ONLY")) scenery_debug_frame(*board, f);   // (the debug switches, on a special's run alone)
        if (k == 2 && toys.hit_art.empty() && f >= src.record_from) hit_row(*board, toys.hit_art);
        if (f == src.snapshot_at && mem) {
            mem->culling_ram = board->real3d.culling_ram;
            mem->polygon_ram = board->real3d.polygon_ram;
            mem->texture_ram[0] = board->real3d.texture_ram[0];
            mem->texture_ram[1] = board->real3d.texture_ram[1];
        }
        if (!board->frame_3d_ready) continue;
        board->frame_3d_ready = false;
        if (f < src.record_from) continue;
        Scene::record(board->real3d, rec);
        if (!rec.have_cam) continue;
        float car[64][3];
        uint8_t kind[64];
        for (int c = 0; c < ncars; c++) {
            for (int j = 0; j < 3; j++) car[c][j] = busf(*board, src.cars + c * src.car_stride + 0x1C + 4 * j);
            kind[c] = uint8_t(bus32(*board, src.cars + c * src.car_stride + (src.toy_kind & ~3u)) >> (24 - 8 * (src.toy_kind & 3)));
        }
        if (kind[0] != k) { err = src.what + ": the car picked is kind " + std::to_string(kind[0]); return false; }
        static const bool print_new = getenv("M3_PRINT_SPECIAL_NEW") != nullptr;   // debug: nodes within 30 of car 0 after START (SPECIAL_ACT on)
        if (print_new && f >= SPECIAL_ACT && f <= SPECIAL_ACT + 60)
            for (size_t i = 0; i < rec.obj_nodes.size(); i++) {
                const float* a = &rec.obj_at[i * 3];
                const float dx = a[0] - car[0][0], dy = a[1] - car[0][1], dz = a[2] - car[0][2];
                if (dx * dx + dy * dy + dz * dz < 30 * 30) fprintf(stderr, "special %d f%llu node %x at %+.2f %+.2f %+.2f\n", k, (unsigned long long)f, rec.obj_nodes[i], dx, dy, dz);
            }
        // the shell's node: the program's object 0x77d (its object table at 0x1df488, read by 0x8bfc)
        if (k == 2 || k == 3) toys.act(rec, car[0], f, SPECIAL_ACT, k == 2 ? bus32(*board, 0x1DF488 + 0x77D * 4) : ~0u);
        if (f < SPECIAL_ACT) toys.frame(rec, car, kind, ncars, src.toy_r, f);
    }
    if (toys.eye_n)   // the chase camera, as the race saw it
        for (ToyRecorder::Parts* p : {&toys.best[k], &toys.loose[k]})
            for (int j = 0; j < 3; j++) p->eye[j] = float(toys.eye_sum[j] / toys.eye_n);
    return true;
}
} // namespace

static DomePack& pack_scratch() { static DomePack p; return p; }
bool make_scenery_pack(const std::string& data, const ScenerySource& src, const std::string& out, std::string& err,
                       const std::function<void(float)>& progress) {
    if (const char* only = getenv("M3_SPECIAL_ONLY")) {   // debug: special N's own run alone (nothing written)
        ToyRecorder t;
        if (!record_special(data, atoi(only), t, nullptr, err)) return false;
        t.finish(pack_scratch(), 64);
        if (const char* hp = getenv("M3_HIT_ART_RAW"); hp && !t.hit_art.empty())   // debug: the tank's hit row art, raw RGBA (224 wide)
            if (FILE* fp = fopen(hp, "wb")) { fwrite(t.hit_art.data(), 4, t.hit_art.size(), fp); fclose(fp); }
        err = "M3_SPECIAL_ONLY: done";
        return false;
    }
    auto board = std::make_unique<Model3>();
    d2_attach(*board);   // Cab603's hooks (d2_board.h)
    if (!board->load(data, err)) return false;
    board->sound_enabled = false;
    board->rtc.fixed = PACK_CLOCK;
    // a new EEPROM: the game writes its settings (LINK ID MASTER), then LINK ID
    // SINGLE (record +18 = 0, in both games) and power on again
    board->power_on();
    board->enable_recompiler();
    if (!board->single_if_new(err)) return false;

    DomePack pack;
    std::vector<std::vector<uint32_t>> sets;
    // instances: the same node with the same matrix (to 1/100 of a unit) is one
    std::unordered_map<std::string, uint32_t> index;
    SectionRecord rec;
    rec.ranges = src.ranges;
    rec.objects = src.objects;
    // objects: the same node with a matrix within a tolerance is one (their
    // matrices are the game's per frame, so not always equal to 1/100);
    // found by node and a 2-unit grid of their place, neighbours searched
    std::unordered_map<uint64_t, std::vector<uint32_t>> obj_grid;
    auto obj_cell = [](uint32_t node, int x, int y, int z) {
        return (uint64_t(node) << 40) ^ (uint64_t(uint32_t(x) & 0xfff) << 24) ^ (uint64_t(uint32_t(y) & 0xfff) << 12) ^ uint64_t(uint32_t(z) & 0xfff);
    };
    std::vector<uint32_t> obj_list;     // all samples' objects in turn
    std::vector<uint32_t> obj_count;    // per sample
    size_t obj_near_cars = 0;
    static const bool print_objects = getenv("M3_PRINT_OBJECTS") != nullptr;   // debug: what the objects are
    struct Where { float lo[3], hi[3]; uint64_t f0 = 0, f1 = 0, n = 0, near = 0; };
    std::map<uint32_t, Where> node_where;
    pack.mem.step = src.step;
    const uint32_t LAST = getenv("M3_PACK_LAST") ? uint32_t(atoi(getenv("M3_PACK_LAST"))) : src.last;   // debug: the run longer or shorter
    Steerer steerer;
    ToyRecorder toys;
    for (uint64_t f = 0; f < LAST; f++) {
        drive_inputs(*board, src, steerer, f, LAST);
        board->run_frame();
        if (scenery_debug_frame) scenery_debug_frame(*board, f);
        if (src.art.layer >= 0 && pack.hud_art.empty()) {   // the tile art, the first frame the game shows it
            const ScenerySource::TileArt& a = src.art;
            auto word = [&](int c, int r) {
                const int i = r * 64 + c;
                const uint8_t* p = board->tile_ram.data() + a.layer * 0x2000 + (i & ~1) * 2;
                const uint32_t w = uint32_t(p[0]) | p[1] << 8 | p[2] << 16 | uint32_t(p[3]) << 24;
                return (i & 1) ? uint16_t(w) : uint16_t(w >> 16);
            };
            if (word(a.col, a.row) == a.first) {
                const int w = a.cols * 8, h = a.rows * 8;
                pack.hud_art.assign(2 + size_t(w) * h + 64, 0);
                pack.hud_art[0] = uint32_t(w); pack.hud_art[1] = uint32_t(h);
                uint32_t px[64];
                for (int r = 0; r < a.rows; r++)
                    for (int c = 0; c < a.cols; c++) {
                        TileGen::tile_rgba(*board, a.layer, uint16_t(a.first + r * a.cols + c), px);
                        for (int y = 0; y < 8; y++) memcpy(&pack.hud_art[2 + size_t(r * 8 + y) * w + c * 8], px + y * 8, 32);
                    }
                TileGen::tile_rgba(*board, a.layer, a.pin, &pack.hud_art[2 + size_t(w) * h]);
            }
        }
        if (board->frame_3d_ready) {
            board->frame_3d_ready = false;
            if (f >= src.record_from) {
                Scene::record(board->real3d, rec);
                if (rec.have_cam && !rec.nodes.empty()) {
                    std::vector<uint32_t> set;
                    for (size_t k = 0; k < rec.nodes.size(); k++) {
                        std::string key(reinterpret_cast<const char*>(&rec.nodes[k]), 4);
                        for (int e = 0; e < 12; e++) {
                            int32_t q = int32_t(std::lround(rec.rel[k * 12 + e] * 100.0f));
                            key.append(reinterpret_cast<const char*>(&q), 4);
                        }
                        auto it = index.find(key);
                        if (it == index.end()) {
                            it = index.emplace(key, uint32_t(pack.sections.size())).first;
                            pack.sections.push_back(rec.nodes[k]);
                            pack.mats.insert(pack.mats.end(), &rec.rel[k * 12], &rec.rel[k * 12] + 12);
                        }
                        set.push_back(it->second);
                    }
                    sets.push_back(std::move(set));
                    static const std::pair<uint32_t, uint32_t> sec_range = [] {   // debug: M3_PRINT_SECTION_RANGE=LO-HI: those sections' places (world), every 10 frames
                        unsigned lo = 0, hi = 0;
                        if (const char* h = getenv("M3_PRINT_SECTION_RANGE")) sscanf(h, "%x-%x", &lo, &hi);
                        return std::pair<uint32_t, uint32_t>(lo, hi);
                    }();
                    if (sec_range.second && f % 10 == 0)
                        for (size_t k = 0; k < rec.nodes.size(); k++)
                            if (rec.nodes[k] >= sec_range.first && rec.nodes[k] < sec_range.second)
                                fprintf(stderr, "section f%llu: node %x at %.2f %.2f %.2f\n", (unsigned long long)f, rec.nodes[k],
                                        rec.rel[k * 12 + 9] + rec.cam[0], rec.rel[k * 12 + 10] + rec.cam[1], rec.rel[k * 12 + 11] + rec.cam[2]);
                    // the objects: not near a car; each instance once a sample
                    float car[64][3];
                    const int ncars = std::min(src.ncars, 64);
                    for (int c = 0; c < ncars; c++)
                        for (int j = 0; j < 3; j++) car[c][j] = busf(*board, src.cars + c * src.car_stride + 0x1C + 4 * j);
                    if (src.toys) {
                        uint8_t kind[64];
                        for (int c = 0; c < ncars; c++) kind[c] = uint8_t(bus32(*board, src.cars + c * src.car_stride + (src.toy_kind & ~3u)) >> (24 - 8 * (src.toy_kind & 3)));
                        toys.frame(rec, car, kind, ncars, src.toy_r, f);
                    }
                    const size_t before = obj_list.size();
                    if (!src.track.empty()) pack.track_first.push_back(uint32_t(pack.track_nodes.size()));
                    for (size_t k = 0; k < rec.obj_nodes.size(); k++) {
                        const float* o = &rec.obj_at[k * 3];
                        bool tracked = false;
                        for (auto& r : src.track) tracked = tracked || (rec.obj_nodes[k] >= r.first && rec.obj_nodes[k] < r.second);
                        if (tracked) {   // on the game's clock (near cars too: the rat crosses the road)
                            pack.track_nodes.push_back(rec.obj_nodes[k]);
                            pack.track_mats.insert(pack.track_mats.end(), &rec.obj_rel[k * 12], &rec.obj_rel[k * 12] + 12);
                            continue;
                        }
                        bool near_car = src.has_box && std::hypot(o[0] - src.box[0], o[2] - src.box[1]) < src.car_near;
                        for (int c = 0; c < ncars && !near_car; c++) {
                            const float dx = o[0] - car[c][0], dy = o[1] - car[c][1], dz = o[2] - car[c][2];
                            near_car = dx * dx + dy * dy + dz * dz < src.car_near * src.car_near;
                        }
                        static const long print_node = getenv("M3_PRINT_NODE") ? strtol(getenv("M3_PRINT_NODE"), nullptr, 16) : -1;   // debug: that node's objects, world origin, every 10 frames
                        static float near_at[3] = {0, 0, -1};   // debug: M3_PRINT_NEAR=X,Z,R: objects within R of (X, Z), every 10 frames
                        if (near_at[2] < 0) { near_at[2] = 0; if (const char* n = getenv("M3_PRINT_NEAR")) sscanf(n, "%f,%f,%f", &near_at[0], &near_at[1], &near_at[2]); }
                        if (near_at[2] > 0 && f % 10 == 0 && std::hypot(o[0] - near_at[0], o[2] - near_at[1]) < near_at[2])
                            fprintf(stderr, "near f%llu: node %x at %.2f %.2f %.2f%s matrix %.3f %.3f %.3f | %.3f %.3f %.3f | %.3f %.3f %.3f | %.2f %.2f %.2f\n", (unsigned long long)f, rec.obj_nodes[k], o[0], o[1], o[2], near_car ? " (near a car)" : "",
                                    rec.obj_rel[k * 12], rec.obj_rel[k * 12 + 1], rec.obj_rel[k * 12 + 2], rec.obj_rel[k * 12 + 3], rec.obj_rel[k * 12 + 4], rec.obj_rel[k * 12 + 5],
                                    rec.obj_rel[k * 12 + 6], rec.obj_rel[k * 12 + 7], rec.obj_rel[k * 12 + 8], rec.obj_rel[k * 12 + 9], rec.obj_rel[k * 12 + 10], rec.obj_rel[k * 12 + 11]);
                        if (rec.obj_nodes[k] == uint32_t(print_node) && f % 10 == 0)
                            fprintf(stderr, "node %x f%llu: %.2f %.2f %.2f%s\n", unsigned(print_node), (unsigned long long)f, o[0], o[1], o[2], near_car ? " (near a car)" : "");
                        if (print_objects) {   // debug: where each node's objects were, over which frames (also those near cars)
                            auto& r = node_where[rec.obj_nodes[k]];
                            if (!r.n) { r.lo[0] = r.hi[0] = o[0]; r.lo[1] = r.hi[1] = o[1]; r.lo[2] = r.hi[2] = o[2]; r.f0 = f; }
                            for (int j = 0; j < 3; j++) { r.lo[j] = std::min(r.lo[j], o[j]); r.hi[j] = std::max(r.hi[j], o[j]); }
                            r.f1 = f; r.n++; if (near_car) r.near++;
                        }
                        if (near_car) { obj_near_cars++; continue; }
                        const float* m = &rec.obj_rel[k * 12];
                        const int gx = int(std::floor(m[9] / 2)), gy = int(std::floor(m[10] / 2)), gz = int(std::floor(m[11] / 2));
                        uint32_t id = ~0u;
                        for (int a = -1; a <= 1 && id == ~0u; a++)
                            for (int b = -1; b <= 1 && id == ~0u; b++)
                                for (int c = -1; c <= 1 && id == ~0u; c++) {
                                    auto it = obj_grid.find(obj_cell(rec.obj_nodes[k], gx + a, gy + b, gz + c));
                                    if (it == obj_grid.end()) continue;
                                    for (uint32_t cand : it->second) {
                                        if (pack.obj_nodes[cand] != rec.obj_nodes[k]) continue;
                                        const float* p = &pack.obj_mats[size_t(cand) * 12];
                                        bool same = true;
                                        for (int e = 0; e < 12 && same; e++) same = std::fabs(p[e] - m[e]) < (e < 9 ? 0.01f : 0.05f);
                                        if (same) { id = cand; break; }
                                    }
                                }
                        if (id == ~0u) {
                            id = uint32_t(pack.obj_nodes.size());
                            pack.obj_nodes.push_back(rec.obj_nodes[k]);
                            pack.obj_mats.insert(pack.obj_mats.end(), m, m + 12);
                            obj_grid[obj_cell(rec.obj_nodes[k], gx, gy, gz)].push_back(id);
                        }
                        if (std::find(obj_list.begin() + before, obj_list.end(), id) == obj_list.end()) obj_list.push_back(id);
                    }
                    obj_count.push_back(uint32_t(obj_list.size() - before));
                    static const std::pair<uint32_t, uint32_t> obj_range = [] {   // debug: M3_PRINT_OBJ_RANGE=LO-HI: per frame, that node range's objects reached and kept
                        unsigned lo = 0, hi = 0;
                        if (const char* h = getenv("M3_PRINT_OBJ_RANGE")) sscanf(h, "%x-%x", &lo, &hi);
                        return std::pair<uint32_t, uint32_t>(lo, hi);
                    }();
                    if (obj_range.second) {
                        size_t reached = 0, kept = 0;
                        for (uint32_t nd : rec.obj_nodes) reached += nd >= obj_range.first && nd < obj_range.second;
                        for (size_t j = before; j < obj_list.size(); j++) kept += pack.obj_nodes[obj_list[j]] >= obj_range.first && pack.obj_nodes[obj_list[j]] < obj_range.second;
                        fprintf(stderr, "objrange f%llu sample %zu cam %.1f %.1f %.1f: %zu reached, %zu kept\n", (unsigned long long)f, sets.size() - 1,
                                rec.cam[0], rec.cam[1], rec.cam[2], reached, kept);
                    }
                    if (print_objects && f % 500 == 0) {
                        fprintf(stderr, "objects %llu: cam %.0f %.0f %.0f, %zu reached, %zu kept, %zu instances so far, %zu near cars so far\n",
                                (unsigned long long)f, rec.cam[0], rec.cam[1], rec.cam[2], rec.obj_nodes.size(), obj_list.size() - before,
                                pack.obj_nodes.size(), obj_near_cars);
                        for (int c = 0; c < ncars; c++) fprintf(stderr, "  car %d: %.1f %.1f %.1f\n", c, car[c][0], car[c][1], car[c][2]);
                    }
                    pack.cams.insert(pack.cams.end(), rec.cam, rec.cam + 3);
                    if (!rec.have_light) {   // (not expected: the first section is always seen) the last sample's again
                        if (pack.lights.size() >= DomePack::LIGHT) for (int j = 0; j < DomePack::LIGHT; j++) rec.light[j] = pack.lights[pack.lights.size() - DomePack::LIGHT + j];
                    }
                    pack.lights.insert(pack.lights.end(), rec.light, rec.light + DomePack::LIGHT);
                }
            }
        }
        if (f == src.snapshot_at) {
            if (src.sky_layer >= 0) {
                pack.sky_art.assign(512 * 384, 0);
                TileGen::draw_plane(*board, src.sky_layer, pack.sky_art.data());
            }
            pack.mem.culling_ram = board->real3d.culling_ram;
            pack.mem.polygon_ram = board->real3d.polygon_ram;
            pack.mem.texture_ram[0] = board->real3d.texture_ram[0];
            pack.mem.texture_ram[1] = board->real3d.texture_ram[1];
        }
        if (progress && f % 100 == 0) progress(float(f) / LAST);
    }
    if (sets.size() < src.min_frames || pack.sections.size() < src.min_sections) {
        err = src.what + " did not go as expected (" + std::to_string(sets.size()) + " frames, " +
              std::to_string(pack.sections.size()) + " sections)";
        return false;
    }
    if (src.toys && src.specials) {
        // SB's special cars, each from a short run of its own (at once, a board each;
        // the race's board let go first: SB bakes no light, the only later use)
        if (!src.probes) board.reset();
        ToyRecorder sp[4];
        std::string serr[4];
        bool ok[4] = {};
        static const bool check_mem = getenv("M3_PRINT_SPECIAL_MEM") != nullptr;   // debug: their memories against the race's
        // the bus, tank and rocket are among the AI's toys (the same nodes, the
        // same memories); the cat is drawn in the player's model slot (culling
        // RAM 0x30000; polygon RAM from 0x80A, a 256-texel-wide texture block),
        // the 911's in the race run: the pack keeps the cat run's memories, the
        // same but for that slot, which Daytona never draws
        constexpr int CAT = 1;
        std::vector<Real3D> smem(4);
        // a board each (~420 MB with its translated code): all four at once took
        // SB's pack to 1.7 GB, and Android killed the app making it on a 4 GB
        // phone beside the game (TECHNICAL 17 "SUPER BEGINNER's pack on a 4 GB
        // phone"): at most one at once per 2 GB of the machine's memory past
        // the first 2 (4 GB: one; 8 GB: three; 12 GB: all four); M3_SPECIAL_RUNS=N
        static const int at_once = [] {
            if (const char* e = getenv("M3_SPECIAL_RUNS")) return std::clamp(atoi(e), 1, 4);
            const int64_t gb = plat::physical_memory() >> 30;
            return gb <= 0 ? 4 : std::clamp(int(gb / 2) - 1, 1, 4);   // unknown: as before
        }();
        for (int k0 = 0; k0 < 4; k0 += at_once) {
            std::vector<std::thread> runs;
            for (int k = k0; k < std::min(4, k0 + at_once); k++)
                runs.emplace_back([&, k] { plat::name_thread("special maker"); ok[k] = record_special(data, k, sp[k], check_mem || k == CAT ? &smem[k] : nullptr, serr[k]); });
            for (auto& t : runs) t.join();
        }
        for (int k = 0; k < 4; k++) {
            if (!ok[k]) { err = serr[k]; return false; }
            toys.best[k] = sp[k].best[k];
            toys.loose[k] = sp[k].loose[k];
            if (!sp[k].flame.empty()) toys.flame = sp[k].flame;
            if (!sp[k].shell.nodes.empty()) toys.shell = sp[k].shell;
            if (!sp[k].hit_art.empty()) pack.hit_art = sp[k].hit_art;
            if (sp[k].pose_kind == k) { toys.poses = sp[k].poses; toys.pose_kind = k; }
            if (check_mem) {
                const ToyRecorder::Parts& p = sp[k].best[k].nodes.empty() ? sp[k].loose[k] : sp[k].best[k];
                auto diff = [](const auto& a, const auto& b) { size_t n = 0; for (size_t i = 0; i < a.size() && i < b.size(); i++) n += a[i] != b[i]; return n; };
                fprintf(stderr, "special %d: words differing from the race's memories: culling %zu, polygon %zu, textures %zu + %zu; parts' nodes:", k,
                        diff(smem[k].culling_ram, pack.mem.culling_ram), diff(smem[k].polygon_ram, pack.mem.polygon_ram),
                        diff(smem[k].texture_ram[0], pack.mem.texture_ram[0]), diff(smem[k].texture_ram[1], pack.mem.texture_ram[1]));
                auto spans = [](const char* what, const auto& a, const auto& b) {   // where they differ: runs of words (gaps < 64 joined)
                    fprintf(stderr, " %s:", what);
                    size_t i = 0, shown = 0;
                    while (i < a.size() && i < b.size() && shown < 12) {
                        if (a[i] == b[i]) { i++; continue; }
                        size_t j = i, last = i;
                        while (j < a.size() && j < b.size() && j - last < 64) { if (a[j] != b[j]) last = j; j++; }
                        fprintf(stderr, " %zx-%zx", i, last + 1); shown++; i = j;
                    }
                };
                spans("polygon", smem[k].polygon_ram, pack.mem.polygon_ram);
                spans("tex1", smem[k].texture_ram[1], pack.mem.texture_ram[1]);
                for (uint32_t n : p.nodes) {
                    size_t d = 0;
                    for (uint32_t w = n; w < n + 16 && w < smem[k].culling_ram.size(); w++) d += smem[k].culling_ram[w] != pack.mem.culling_ram[w];
                    fprintf(stderr, " %x(%zu)", n, d);
                }
                fprintf(stderr, "\n");
            }
        }
        if (smem[CAT].culling_ram != pack.mem.culling_ram) { err = src.what + ": the cat's run loaded other scenery"; return false; }
        pack.mem.polygon_ram = std::move(smem[CAT].polygon_ram);
        pack.mem.texture_ram[0] = std::move(smem[CAT].texture_ram[0]);
        pack.mem.texture_ram[1] = std::move(smem[CAT].texture_ram[1]);
    }
    if (src.toys) {
        toys.finish(pack, std::min(src.ncars, 64));
        // the recorded cars' parts that escaped the near-car test (a car's
        // far end) are not scenery: left out of the objects (the toys are drawn
        // at Daytona's cars instead)
        std::set<uint32_t> parts(pack.toy_nodes.begin(), pack.toy_nodes.end());
        std::vector<uint32_t> list, count;
        size_t at = 0, dropped = 0;
        for (uint32_t n : obj_count) {
            uint32_t kept = 0;
            for (uint32_t j = 0; j < n; j++, at++)
                if (parts.count(pack.obj_nodes[obj_list[at]])) dropped++;
                else { list.push_back(obj_list[at]); kept++; }
            count.push_back(kept);
        }
        obj_list = std::move(list);
        obj_count = std::move(count);
        static const bool print = getenv("M3_PRINT_TOYS") != nullptr;
        if (print) fprintf(stderr, "toys: %zu objects of the cars' parts left out\n", dropped);
    }
    if (src.objects) {
        pack.obj_first.assign(1, 0);
        for (uint32_t c : obj_count) pack.obj_first.push_back(pack.obj_first.back() + c);
        pack.obj_ids = std::move(obj_list);
        // moving or still: seen in few samples, or another instance of the
        // same node within 2 units never drawn with it (a toy's poses: a
        // turning one's come round again, so each is seen in many samples and
        // the nearest samples together would draw them all at once; standing
        // pins are drawn together and stay still)
        const size_t no = pack.obj_nodes.size();
        std::vector<uint32_t> sfirst(no + 1, 0), slist(pack.obj_ids.size());
        for (uint32_t id : pack.obj_ids) sfirst[id + 1]++;
        for (size_t i = 0; i < no; i++) sfirst[i + 1] += sfirst[i];
        {
            std::vector<uint32_t> fill(sfirst.begin(), sfirst.end() - 1);
            for (size_t smp = 0; smp + 1 < pack.obj_first.size(); smp++)
                for (uint32_t j = pack.obj_first[smp]; j < pack.obj_first[smp + 1]; j++) slist[fill[pack.obj_ids[j]]++] = uint32_t(smp);
        }
        auto together = [&](uint32_t a, uint32_t b) {
            const uint32_t *p = &slist[sfirst[a]], *pe = &slist[sfirst[a + 1]], *q = &slist[sfirst[b]], *qe = &slist[sfirst[b + 1]];
            while (p < pe && q < qe) { if (*p == *q) return true; if (*p < *q) p++; else q++; }
            return false;
        };
        pack.obj_moving.assign(no, 0);
        size_t by_count = 0, by_pose = 0;
        for (uint32_t i = 0; i < no; i++) {
            if (sfirst[i + 1] - sfirst[i] < OBJ_STILL) { pack.obj_moving[i] = 1; by_count++; continue; }
            const float* m = &pack.obj_mats[size_t(i) * 12];
            const int gx = int(std::floor(m[9] / 2)), gy = int(std::floor(m[10] / 2)), gz = int(std::floor(m[11] / 2));
            bool mv = false;
            for (int a = -1; a <= 1 && !mv; a++)
                for (int b = -1; b <= 1 && !mv; b++)
                    for (int c = -1; c <= 1 && !mv; c++) {
                        auto it = obj_grid.find(obj_cell(pack.obj_nodes[i], gx + a, gy + b, gz + c));
                        if (it == obj_grid.end()) continue;
                        for (uint32_t j : it->second) {
                            if (j == i || pack.obj_nodes[j] != pack.obj_nodes[i]) continue;
                            const float* n = &pack.obj_mats[size_t(j) * 12];
                            const float dx = n[9] - m[9], dy = n[10] - m[10], dz = n[11] - m[11];
                            if (dx * dx + dy * dy + dz * dz < 4.0f && !together(i, j)) { mv = true; break; }
                        }
                    }
            if (mv) { pack.obj_moving[i] = 1; by_pose++; }
        }
        if (print_objects) fprintf(stderr, "objects: %zu moving by their samples, %zu by their poses, %zu still\n", by_count, by_pose, no - by_count - by_pose);
        if (print_objects) {   // debug: by node, instances and the samples they are in
            std::unordered_map<uint32_t, std::pair<uint32_t, uint64_t>> by;
            std::vector<uint32_t> seen(pack.obj_nodes.size(), 0);
            for (uint32_t id : pack.obj_ids) seen[id]++;
            for (size_t i = 0; i < pack.obj_nodes.size(); i++) { auto& e = by[pack.obj_nodes[i]]; e.first++; e.second += seen[i]; }
            std::vector<std::pair<uint32_t, std::pair<uint32_t, uint64_t>>> v(by.begin(), by.end());
            std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.second.second > b.second.second; });
            fprintf(stderr, "objects: %zu instances, %zu listed, %zu near cars dropped; by node (instances, samples):\n",
                    pack.obj_nodes.size(), pack.obj_ids.size(), obj_near_cars);
            for (size_t i = 0; i < v.size() && i < 40; i++) fprintf(stderr, "  %06x %u %llu\n", v[i].first, v[i].second.first, (unsigned long long)v[i].second.second);
            fprintf(stderr, "where (node: x, y, z ranges; frames; listed, near cars):\n");
            for (auto& [n, r] : node_where)
                fprintf(stderr, "  %06x: x %.0f..%.0f y %.0f..%.0f z %.0f..%.0f; f%llu-%llu; %llu, %llu\n", n, r.lo[0], r.hi[0], r.lo[1], r.hi[1], r.lo[2], r.hi[2],
                        (unsigned long long)r.f0, (unsigned long long)r.f1, (unsigned long long)r.n, (unsigned long long)r.near);
        }
    }
    if (!src.track.empty()) pack.track_first.push_back(uint32_t(pack.track_nodes.size()));
    pack.words = uint32_t((pack.sections.size() + 63) / 64);
    pack.bits.assign(sets.size() * pack.words, 0);
    for (size_t i = 0; i < sets.size(); i++)
        for (uint32_t k : sets[i]) pack.bits[i * pack.words + k / 64] |= 1ull << (k % 64);
    size_t slash = out.rfind('/');
    if (slash != std::string::npos) {
        std::string dir;
        for (size_t p = 0; p <= slash; p++) {
            if (out[p] == '/' && !dir.empty()) plat::make_dir(dir);
            dir += out[p];
        }
    }
    if (src.probes) {
        // light along the track (TECHNICAL 5d "Light along the track"): baked
        // from a copy laid out as a load leaves it (objects after the sections,
        // moving ones marked), with the board's video ROM
        DomePack view = pack;
        view.mem.vrom = board->real3d.vrom;
        view.mem.vrom_words = board->real3d.vrom_words;
        view.find_moving();
        bake_probes(view, pack.probes, true, &pack.vlight, &pack.vlight_first);
    }
    if (!pack.save(out)) { err = out + ": not written"; return false; }
    if (progress) progress(1.0f);
    return true;
}

} // namespace m3
