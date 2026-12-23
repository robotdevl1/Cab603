// Widescreen: the race HUD spread out to the sides of a wide picture (our
// code, TECHNICAL.md 11). In a race the HUD is the 2D layers above the 3D
// and a few priority-3 viewports; each piece that lies wholly in the left
// or right part of the arcade's 4:3 picture moves out by the width the wide
// picture adds on that side, so it keeps its distance from the edge.
// Pieces across the middle (the rev counter, the countdown, the big
// messages) stay where they are. HudSpread is Cab603's WideLayout (the
// core's hook, core/video/wide_layout.h): the race HUD and the selects.
#pragma once
#include <cstdint>
#include <vector>
#include "core/video/wide_layout.h"

namespace m3 {
struct Scene;

// a race on screen: Daytona 2's position counter (priority 3, ~110x57, top
// right), its TIME ATTACK's chronograph in the same place, or Scud Race's
// course map (priority 3, 160x160 at 336,192) is there
bool hud_race(const Scene& s);

// a film between black bars (the staff roll): the tile map repeats every 512, so in a wide picture the
// bars' logos came again at the sides; the sides of a bar's lines (black at both ends) are made black
void film_bar_sides(const Scene& s, uint32_t* below, int layer_w);

// the 3D: per viewport, the shift in arcade pixels (0 for all but the HUD's)
void hud_viewport_shifts(const Scene& s, float side, std::vector<float>& shift);

// the 2D: above (layer_w x 384, the arcade's 496 columns in the middle) is
// rewritten: the middle 496 columns' pieces moved, the rest cleared
// moving_rows (384, optional): lines a layer scrolls across (banners):
// drawn their whole width (a marquee: the tile map repeats every 512)
void hud_spread_layer(uint32_t* above, int layer_w, const uint8_t* moving_rows = nullptr);
// our own overlay (SB's bowling) spread: a piece wholly left of the middle
// to the left edge, wholly right to the right, across it (a message) and
// the bottom row (from line 344: the tank's hit counters) kept
void hud_spread_overlay(uint32_t* overlay, int layer_w);


// ---- Daytona 2's car select and AT/MT select: the turntable spread ----
// Each car is a priority-3 viewport of the picture's full height and part of
// its width; the badges are 3D plates with 2D labels. Each car, and each
// plate with the 2D pieces over it, moves out from the middle: a piece at
// distance d goes to d * k (k = select_spread_factor). Title and message box stay.
bool hud_select(const Scene& s);
float select_spread_factor(float side);   // side: arcade pixels the wide picture adds a side

struct SpreadPiece { int x0, x1, y0, y1; };   // a 2D piece of the 496x384 picture
// per viewport its shift (arcade pixels), per piece its move
void select_spread(const Scene& s, float k, const std::vector<SpreadPiece>& pieces,
                   std::vector<float>& vp_shift, std::vector<int>* piece_move);
// the above layer rewritten (pieces moved, the rest cleared); its pieces kept
// for the frames the layer is not drawn again
void select_spread_layer(uint32_t* above, int layer_w, const Scene& s, float k, std::vector<SpreadPiece>& pieces);

// Cab603's widescreen layout (one per renderer): a race (hud_race) its HUD
// spread, Daytona 2's car / AT-MT select (hud_select) its turntable spread
class HudSpread : public WideLayout {
public:
    bool frame(const Scene& s, int layer_w) override;
    void layers(const Scene& s, uint32_t* above, uint32_t* overlay, int layer_w, const uint8_t* moving_rows) override;
    void viewport_shifts(const Scene& s, float side, std::vector<float>& shift) override;
private:
    bool race = false;
    float select_k = 0;                     // > 0: a select's spread factor
    std::vector<SpreadPiece> select_pieces; // the select's 2D pieces, from the last layer drawn
};

} // namespace m3
