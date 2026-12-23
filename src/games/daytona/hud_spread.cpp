// Widescreen HUD spread (our code). TECHNICAL.md 11.
#include "hud_spread.h"
#include "core/video/scene.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace m3 {

namespace {
constexpr float LEFT_END = 496 * 0.34f, RIGHT_START = 496 * 0.66f;   // a piece wholly left / right of these moves
float side_of(float x0, float x1) { return x1 <= LEFT_END ? -1.0f : x0 >= RIGHT_START ? 1.0f : 0.0f; }
// a full-screen viewport's polygons (the course map) are judged by a wider
// band: the map turns with the car and a Scud course's map (scaled to PE's
// size) reaches left to x ~322, across RIGHT_START (bug 26: it jumped); the
// rev counter's dial ends before x ~246
constexpr float FULL_LEFT_END = 496 * 0.42f, FULL_RIGHT_START = 496 * 0.58f;
float full_side_of(float x0, float x1) { return x1 <= FULL_LEFT_END ? -1.0f : x0 >= FULL_RIGHT_START ? 1.0f : 0.0f; }
bool full_screen(const SceneViewport& v) { return v.x <= 1.0f && v.x + v.w >= 495.0f; }
// where a viewport's polygons land on the 496x384 picture (as the vertex shader projects them)
bool viewport_box(const Scene& s, const SceneViewport& v, float& x0, float& x1, float& y0, float& y1) {
    x0 = y0 = 1e9f; x1 = y1 = -1e9f;
    auto take = [&](const std::vector<SceneVertex>& vs, uint32_t first, uint32_t n) {
        for (uint32_t k = first; k < first + n && k < vs.size(); k++) {
            float w = -vs[k].pos[2];
            if (w <= 1e-6f) continue;
            float x = v.x + (vs[k].pos[0] * v.sx * 0.5f / w + v.cx + 1.0f) * 0.5f * v.w;
            float y = v.y + (vs[k].pos[1] * v.sy * 0.5f / w + 1.0f) * 0.5f * v.h;
            x0 = std::min(x0, x); x1 = std::max(x1, x);
            y0 = std::min(y0, y); y1 = std::max(y1, y);
        }
    };
    take(s.opaque, v.first_opaque, v.opaque_count);
    take(s.alpha, v.first_alpha, v.alpha_count);
    return x0 <= x1;
}
}

bool hud_race(const Scene& s) {
    for (const auto& v : s.viewports) {
        if (v.priority != 3) continue;
        // Daytona 2: the position counter (~110x57, top right)
        if (v.w > 95 && v.w < 125 && v.h > 45 && v.h < 70 && v.x > 300 && v.y < 60) return true;
        // Scud Race: the course map (160x160 at 336,192, bottom right)
        if (v.w > 150 && v.w < 170 && v.h > 150 && v.h < 170 && v.x > 320 && v.y > 170) return true;
        // Daytona 2's TIME ATTACK: no position counter; its chronograph is in
        // that place, in a full-screen viewport (1082 triangles at 384-480,
        // 8-104, still; the play demo's wheel and pedals have 228)
        if (full_screen(v) && v.opaque_count >= 2400) {   // (vertices)
            float x0, x1, y0, y1;
            if (viewport_box(s, v, x0, x1, y0, y1) && x0 > 376 && x1 < 488 && y0 >= 0 && y1 < 112) return true;
        }
    }
    return false;
}

void film_bar_sides(const Scene& s, uint32_t* below, int layer_w) {
    if (layer_w <= 496) return;
    const SceneViewport* film = nullptr;   // the one with the most drawn
    for (const SceneViewport& v : s.viewports) if (!film || v.opaque_count > film->opaque_count) film = &v;
    if (!film || !full_screen(*film)) return;
    const int y0 = std::clamp(int(std::lround(film->y)), 0, 384), y1 = std::clamp(int(std::lround(film->y + film->h)), y0, 384);
    const int xoff = (layer_w - 496) / 2;
    auto black = [](uint32_t p) { return (p >> 24) && !(p & 0xF8F8F8); };
    for (int y = 0; y < 384; y++) {
        if (y >= y0 && y < y1) continue;
        uint32_t* row = below + size_t(y) * size_t(layer_w);
        if (!black(row[xoff]) || !black(row[xoff + 495])) continue;
        std::fill(row, row + xoff, row[xoff]);
        std::fill(row + xoff + 496, row + layer_w, row[xoff + 495]);
    }
}

void hud_viewport_shifts(const Scene& s, float side, std::vector<float>& shift) {
    shift.assign(s.viewports.size(), 0.0f);
    for (size_t i = 0; i < s.viewports.size(); i++) {
        const SceneViewport& v = s.viewports[i];
        if (v.priority != 3) continue;
        float x0 = v.x, x1 = v.x + v.w;
        if (full_screen(v)) {
            // where its polygons land (as the vertex shader projects them)
            x0 = 1e9f; x1 = -1e9f;
            auto take = [&](const std::vector<SceneVertex>& vs, uint32_t first, uint32_t n) {
                for (uint32_t k = first; k < first + n && k < vs.size(); k++) {
                    float w = -vs[k].pos[2];
                    if (w <= 1e-6f) continue;
                    float nx = vs[k].pos[0] * v.sx * 0.5f / w + v.cx;
                    float x = v.x + (nx + 1.0f) * 0.5f * v.w;
                    x0 = std::min(x0, x); x1 = std::max(x1, x);
                }
            };
            take(s.opaque, v.first_opaque, v.opaque_count);
            take(s.alpha, v.first_alpha, v.alpha_count);
            if (x0 > x1) continue;
        }
        shift[i] = (full_screen(v) ? full_side_of(x0, x1) : side_of(x0, x1)) * side;
        static const bool dbg = getenv("M3_PRINT_SPREAD") != nullptr;   // debug
        if (dbg) fprintf(stderr, "hud vp %zu %.0f,%.0f %.0fx%.0f%s: x %.1f-%.1f shift %.0f\n", i, v.x, v.y, v.w, v.h,
                         full_screen(v) ? " full" : "", x0, x1, shift[i]);
    }
}

namespace {
constexpr int CW = 62, CH = 48;   // 8x8 cells of the 496x384 picture
// the above layer's pieces (its middle 496 columns' 8x8 cells with anything
// in them, joined to their 8 neighbours); rows for which skip(y) is true not looked at
template <class Skip>
void label_pieces(const uint32_t* src, int layer_w, Skip skip, int (&label)[CH][CW], std::vector<SpreadPiece>& boxes) {
    const int xoff = (layer_w - 496) / 2;
    uint8_t occ[CH][CW];
    memset(occ, 0, sizeof occ);
    for (int y = 0; y < 384; y++) {
        if (skip(y)) continue;
        const uint32_t* row = src + size_t(y) * layer_w + xoff;
        for (int x = 0; x < 496; x++)
            if (row[x]) occ[y >> 3][x >> 3] = 1;
    }
    memset(label, -1, sizeof label);
    boxes.clear();
    std::vector<std::pair<int, int>> stack;
    for (int cy = 0; cy < CH; cy++)
        for (int cx = 0; cx < CW; cx++) {
            if (!occ[cy][cx] || label[cy][cx] >= 0) continue;
            int id = int(boxes.size());
            SpreadPiece b{cx, cx, cy, cy};
            stack.assign(1, {cx, cy});
            label[cy][cx] = id;
            while (!stack.empty()) {
                auto [x, y] = stack.back();
                stack.pop_back();
                b.x0 = std::min(b.x0, x); b.x1 = std::max(b.x1, x);
                b.y0 = std::min(b.y0, y); b.y1 = std::max(b.y1, y);
                for (int dy = -1; dy <= 1; dy++)
                    for (int dx = -1; dx <= 1; dx++) {
                        int nx = x + dx, ny = y + dy;
                        if (nx < 0 || ny < 0 || nx >= CW || ny >= CH || !occ[ny][nx] || label[ny][nx] >= 0) continue;
                        label[ny][nx] = id;
                        stack.push_back({nx, ny});
                    }
            }
            boxes.push_back(SpreadPiece{b.x0 * 8, b.x1 * 8 + 8, b.y0 * 8, b.y1 * 8 + 8});
        }
}

// the layer rewritten: each piece moved by move[label], the rest cleared;
// rows for which whole(y) is true copied their whole width
template <class Whole>
void move_pieces(uint32_t* above, int layer_w, const std::vector<uint32_t>& src, const int (&label)[CH][CW],
                 const std::vector<int>& move, Whole whole) {
    const int xoff = (layer_w - 496) / 2;
    std::fill(above, above + size_t(layer_w) * 384, 0u);
    for (int y = 0; y < 384; y++) {
        const uint32_t* row = src.data() + size_t(y) * layer_w + xoff;
        uint32_t* out = above + size_t(y) * layer_w;
        if (whole(y)) {   // a banner going across: its whole width (the map's 512 repeat goes on)
            memcpy(out, row - xoff, size_t(layer_w) * 4);
            continue;
        }
        for (int x = 0; x < 496; x++) {
            if (!row[x]) continue;
            int l = label[y >> 3][x >> 3];
            int nx = x + xoff + (l >= 0 ? move[size_t(l)] : 0);
            if (nx >= 0 && nx < layer_w) out[nx] = row[x];
        }
    }
}
}

void hud_spread_layer(uint32_t* above, int layer_w, const uint8_t* moving_rows) {
    if (layer_w <= 496) return;
    const int side = (layer_w - 496) / 2;
    static thread_local std::vector<uint32_t> src;
    src.assign(above, above + size_t(layer_w) * 384);
    auto moving = [&](int y) { return moving_rows && moving_rows[y]; };
    static thread_local int label[CH][CW];
    std::vector<SpreadPiece> boxes;
    label_pieces(src.data(), layer_w, moving, label, boxes);
    std::vector<int> move(boxes.size());
    for (size_t i = 0; i < boxes.size(); i++)
        move[i] = int(side_of(float(boxes[i].x0), float(boxes[i].x1)) * float(side));
    move_pieces(above, layer_w, src, label, move, moving);
}

void hud_spread_overlay(uint32_t* overlay, int layer_w) {
    if (layer_w <= 496) return;
    const int side = (layer_w - 496) / 2;
    static thread_local std::vector<uint32_t> src;
    src.assign(overlay, overlay + size_t(layer_w) * 384);
    static thread_local int label[CH][CW];
    std::vector<SpreadPiece> boxes;
    label_pieces(src.data(), layer_w, [](int) { return false; }, label, boxes);
    std::vector<int> move(boxes.size());
    for (size_t i = 0; i < boxes.size(); i++)
        move[i] = boxes[i].y0 >= 43 * 8 ? 0   // the tank's hit counters' row (Scud's, bottom middle): kept together
                : boxes[i].x1 <= 248 ? -side : boxes[i].x0 >= 248 ? side : 0;
    move_pieces(overlay, layer_w, src, label, move, [](int) { return false; });
}

// ---- the selects (car select, AT/MT select) ----

bool hud_select(const Scene& s) {
    int cars = 0;
    for (const auto& v : s.viewports)
        if (v.priority == 3 && v.h >= 380 && v.w >= 200 && v.w < 480 && v.opaque_count >= 300) cars++;   // (vertices)
    return cars >= 2;
}

float select_spread_factor(float side) { return 1.0f + 0.75f * std::max(0.0f, side) / 248.0f; }

void select_spread(const Scene& s, float k, const std::vector<SpreadPiece>& pieces,
                   std::vector<float>& vp_shift, std::vector<int>* piece_move) {
    const size_t nv = s.viewports.size(), np = pieces.size();
    vp_shift.assign(nv, 0.0f);
    if (piece_move) piece_move->assign(np, 0);
    static const bool dbg = getenv("M3_PRINT_SPREAD") != nullptr;   // debug
    auto shift_of = [&](float x0, float x1) { return ((x0 + x1) * 0.5f - 248.0f) * (k - 1.0f); };
    // items: 0..nv-1 the viewports, nv.. the pieces; a plate (a small opaque
    // 3D model) and the 2D pieces over it are joined and move as one
    struct Item { float x0, x1, y0, y1; bool group; };
    std::vector<Item> items(nv + np, Item{0, 0, 0, 0, false});
    std::vector<int> parent(nv + np);
    for (size_t i = 0; i < parent.size(); i++) parent[i] = int(i);
    auto find = [&](int i) { while (parent[size_t(i)] != i) i = parent[size_t(i)] = parent[size_t(parent[size_t(i)])]; return i; };
    for (size_t i = 0; i < nv; i++) {
        const SceneViewport& v = s.viewports[i];
        // the turntable's viewports are the picture's full height (the message box's icon stays)
        if (v.priority != 3 || v.h < 380) continue;
        Item& it = items[i];
        if (!viewport_box(s, v, it.x0, it.x1, it.y0, it.y1)) continue;
        if (v.opaque_count == 0) continue;   // a lone translucent quad (nothing seen): stays
        it.group = v.opaque_count + v.alpha_count < 300;   // a plate or a frame (under 100 triangles); a car moves alone
        if (!it.group) vp_shift[i] = shift_of(it.x0, it.x1);
        if (dbg) fprintf(stderr, "select vp %zu: x %.0f-%.0f y %.0f-%.0f%s\n", i, it.x0, it.x1, it.y0, it.y1, it.group ? " (plate)" : "");
    }
    for (size_t j = 0; j < np; j++) {
        const SpreadPiece& p = pieces[j];
        // between the title (y < 40) and the message box (y >= 288)
        if (p.y0 >= 40 && p.y1 <= 288) items[nv + j] = Item{float(p.x0), float(p.x1), float(p.y0), float(p.y1), true};
    }
    for (size_t a = 0; a < items.size(); a++)
        for (size_t b = a + 1; b < items.size(); b++) {
            const Item &A = items[a], &B = items[b];
            if (!A.group || !B.group) continue;
            // over each other: by half the smaller's width and height (a
            // neighbour's plate only touching a label stays apart)
            float ox = std::min(A.x1, B.x1) - std::max(A.x0, B.x0), oy = std::min(A.y1, B.y1) - std::max(A.y0, B.y0);
            if (ox >= 0.5f * std::min(A.x1 - A.x0, B.x1 - B.x0) && oy >= 0.5f * std::min(A.y1 - A.y0, B.y1 - B.y0))
                parent[size_t(find(int(a)))] = find(int(b));
        }
    std::vector<float> gx0(items.size(), 1e9f), gx1(items.size(), -1e9f);
    for (size_t i = 0; i < items.size(); i++)
        if (items[i].group) {
            int r = find(int(i));
            gx0[size_t(r)] = std::min(gx0[size_t(r)], items[i].x0);
            gx1[size_t(r)] = std::max(gx1[size_t(r)], items[i].x1);
        }
    for (size_t i = 0; i < items.size(); i++) {
        if (!items[i].group) continue;
        int r = find(int(i));
        float sh = shift_of(gx0[size_t(r)], gx1[size_t(r)]);
        if (i < nv) vp_shift[i] = sh;
        else if (piece_move) (*piece_move)[i - nv] = int(std::lround(sh));
        if (dbg && i >= nv) fprintf(stderr, "select piece x %d-%d y %d-%d: group x %.0f-%.0f, %+.0f\n", pieces[i - nv].x0, pieces[i - nv].x1,
                                    pieces[i - nv].y0, pieces[i - nv].y1, gx0[size_t(r)], gx1[size_t(r)], sh);
    }
}

void select_spread_layer(uint32_t* above, int layer_w, const Scene& s, float k, std::vector<SpreadPiece>& pieces) {
    pieces.clear();
    if (layer_w <= 496) return;
    static thread_local std::vector<uint32_t> src;
    src.assign(above, above + size_t(layer_w) * 384);
    static thread_local int label[CH][CW];
    // a select's line scroll is still (the badges' lines at -22): every row's pieces spread
    auto none = [](int) { return false; };
    label_pieces(src.data(), layer_w, none, label, pieces);
    std::vector<float> vs;
    std::vector<int> move;
    select_spread(s, k, pieces, vs, &move);
    move_pieces(above, layer_w, src, label, move, none);
}

// ---- HudSpread: the core's hook (wide_layout.h) ----

bool HudSpread::frame(const Scene& s, int layer_w) {
    race = hud_race(s);
    select_k = !race && hud_select(s) ? select_spread_factor((layer_w - 496) * 0.5f) : 0.0f;
    return race || select_k > 0;
}

void HudSpread::layers(const Scene& s, uint32_t* above, uint32_t* overlay, int layer_w, const uint8_t* moving_rows) {
    const bool spread = race || select_k > 0;
    static const bool print_spread = getenv("M3_PRINT_SPREAD") != nullptr;
    if (print_spread) fprintf(stderr, "spread %d, select %.2f, layer_w %d, moving %d\n", int(spread), select_k, layer_w, moving_rows ? 384 : 0);   // debug
    if (select_k > 0) select_spread_layer(above, layer_w, s, select_k, select_pieces);
    else if (spread) hud_spread_layer(above, layer_w, moving_rows);
    // our own overlay (SB's bowling): spread alone (no banner rows) in a race
    if (overlay && race) hud_spread_overlay(overlay, layer_w);
}

void HudSpread::viewport_shifts(const Scene& s, float side, std::vector<float>& shift) {
    if (select_k > 0) select_spread(s, select_k, select_pieces, shift, nullptr);
    else hud_viewport_shifts(s, side, shift);
}

} // namespace m3
