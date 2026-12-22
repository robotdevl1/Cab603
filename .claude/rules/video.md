---
paths:
  - "core/src/core/video/**"
  - "src/games/**"
  - "core/src/core/tools/headless.cpp"
---
# Renderer, scene walk, widescreen, the dome, Scud scenery (TECHNICAL 5d, 11, 12, 15)

**The core's rule first**: `core/.claude/rules/video.md` (the walk's hooks,
the headless tool's hooks, `.pic` work, smoothing, volk); findings
`core/docs/TECHNICAL.md` 5, 5a-5c, 17. Here, Cab603's part.

The core's walk (`scene.cpp`) knows no game: what a game replaces, swaps,
leaves out of a car's nodes or draws there comes through `SceneExtras`
(`scene_extras.h`, `Scene::extras`, the game's object a scene; hooks that
draw get a `SceneDraw`). Daytona's is `RaceExtras` (`race_extras.*`: the
pack's questions to `DomePack::at_node` / `substitute`, SB's toys, the
special cars' camera, the player's car shadow, the cars' live shadows (`built`; core TECHNICAL 5k); `RaceState` kept from
picture to picture; TECHNICAL 18 "step 3a", "step 3b", "step 3c"): also
the pack's light (`viewport_light`, `car_light`, `lights`, `Substitute::scales`),
the sky's scroll (`RaceExtras::sky_x`) and the pack itself (`RaceExtras::pack`,
`pack_hold`: no `Scene::dome` any more). The bake's walks (`light_bake.cpp`)
use the core's `walk_node`.
Files: Daytona's `hud_spread.*` (its
`HudSpread`: wide HUD; car / AT-MT select spread), `dome.*` (the
dome; a Scud course's scenery: one pack kind; SB's toys and the player's special cars recorded there,
drawn by `race_extras.cpp`), `light_bake.*` (light along the track, baked into
Scud packs), `scenery_packs.*` (Scud packs in the window: load / make in the background).

A Daytona or Scud option or per-frame step of the headless tool goes in
Cab603's `cab::Headless` (`src/games/cab_headless.cpp`), a hook it lacks into
the core's `app::HeadlessGame`.

```
build/cab603_headless --make-scenery N / --make-dome                  # Scud course N's pack / the dome pack
build/cab603_headless --scud-course N --gpu 480x270 ... [--drive 3000]   # grafted in memory; test autopilot
```

Every other command and `M3_*` debug switch (packs, objects, toys, light,
bloom, shadows, Supermodel captures): skill `video-debug`. A new switch goes there.

- A Scud `.pic` needs `--data data/scudplus` with `--from-3d` (the board's step: else drawn as Daytona's).
- Sheet layers 0-1 are the game's, 2-3 the dome's (scene tex0 page bits 20-21).
- The attract (PE, SINGLE EEPROM) runs frame for frame with MAME up to ~3600
  (`SHOT_EVERY=10 SHOT_FROM=N` MAME runs, ~2 min for 1000 frames): the best
  place to compare a car, wheel or HUD picture.
