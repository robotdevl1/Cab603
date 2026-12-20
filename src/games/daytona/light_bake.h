// Light levels along a Scud course (lighting plan Step 2a, TECHNICAL 5d
// "Light along the track"): worked out when a pack is made, on the player's
// machine, from the pack's own scenery. For each recorded camera place a
// probe near the road: how much of the sky it sees and how much of the sun.
// The cars drawn there take their sun and ambient light scaled by it (dark
// in a tunnel, half lit under a bridge). Nothing of the game is in here.
#pragma once
#include <cstdint>
#include <vector>

namespace m3 {

struct DomePack;

// The pack's still scenery as world-space triangles (9 floats each) and, per
// triangle, 1 when the polygon is self-lit (no lighting: lamps, painted
// light). Moving instances, Scud's far backdrop and sea, and see-through
// polygons (other than cut-out ones) are left out. In scene.cpp (the walk).
void pack_triangles(const DomePack& pack, std::vector<float>& tri, std::vector<uint8_t>& self_lit);

// One instance of the pack (its index as loaded) walked for the bake: 16
// floats a polygon, in the walk's order (4 world places, the face normal,
// its vertex count). In scene.cpp.
void pack_polys(const DomePack& pack, size_t instance, std::vector<float>& polys);

// Flame light (proof of concept): the places of the pack's flames (the
// still or moving objects of Scud's flame nodes, 0x34C3E-0x34D74 and
// 0x35008-0x3512A, MEDIUM's), one per place however many nodes it steps
// through, 3 floats each (the middle of what it draws). In scene.cpp.
void pack_flames(const DomePack& pack, std::vector<float>& out);

// The probes for every sample of the pack (DomePack::PROBE floats a sample:
// sun seen, sky seen, both 0..1). self_lit_is_sky: a ray that meets a
// self-lit polygon counts as seeing light. Returns the seconds taken.
// With vlight / vfirst also the scenery's own (lighting 2b): per polygon of
// each still instance 4 slots of (sun, sky) bytes seen at its vertices, over
// the polygon's front side; vfirst: instances + 1 offsets in polygons.
double bake_probes(const DomePack& pack, std::vector<float>& probes, bool self_lit_is_sky = true,
                   std::vector<uint8_t>* vlight = nullptr, std::vector<uint32_t>* vfirst = nullptr);

} // namespace m3
