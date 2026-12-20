// Widescreen: the race HUD spread out to the sides of a wide picture (our
// code, TECHNICAL.md 11). In a race the HUD is the 2D layers above the 3D
// and a few priority-3 viewports; each piece that lies wholly in the left
// or right part of the arcade's 4:3 picture moves out by the width the wide
// picture adds on that side, so it keeps its distance from the edge.
// Pieces across the middle (the rev counter, the countdown, the big
// messages) stay where they are.
#pragma once
#include <cstdint>
#include <vector>

namespace m3 {
struct Scene;

// a race on screen: Daytona 2's position counter (priority 3, ~110x57, top
// right) or Scud Race's course map (priority 3, 160x160 at 336,192) is there
bool hud_race(const Scene& s);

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

// a layer that covers the arcade's whole picture (a screen of its own, a
// flash, a fade over the 3D): its sides filled with each line's end
// pixels; false (unchanged) when it does not cover it
bool cover_sides(uint32_t* layer, int layer_w);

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

} // namespace m3
