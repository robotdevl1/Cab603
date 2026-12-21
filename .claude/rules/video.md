---
paths:
  - "core/src/core/video/**"
  - "src/games/**"
  - "core/src/core/tools/headless.cpp"
---
# Renderer, scene walk, widescreen, the dome, Scud scenery (TECHNICAL 5, 5b, 5c, 11, 12, 15)

The core's walk (`scene.cpp`) knows no game: what a game replaces, swaps,
leaves out of a car's nodes or draws there comes through `SceneExtras`
(`scene_extras.h`, `Scene::extras`, the game's object a scene; hooks that
draw get a `SceneDraw`). Daytona's is `RaceExtras` (`race_extras.*`: the
pack's questions to `DomePack::at_node` / `substitute`, SB's toys, the
special cars' camera, the player's car shadow; `RaceState` kept from
picture to picture; TECHNICAL 18 "step 3a", "step 3b", "step 3c"): also
the pack's light (`viewport_light`, `car_light`, `lights`, `Substitute::scales`),
the sky's scroll (`RaceExtras::sky_x`) and the pack itself (`RaceExtras::pack`,
`pack_hold`: no `Scene::dome` any more). The bake's walks (`light_bake.cpp`)
use the core's `walk_node`.
Files: `wide_layout.*` (the core's plain widescreen, `cover_sides`, and the
`WideLayout` hook: `VkRenderer::set_layout`), Daytona's `hud_spread.*` (its
`HudSpread`: wide HUD; car / AT-MT select spread), `dome.*` (the
dome; a Scud course's scenery: one pack kind; SB's toys and the player's special cars recorded there,
drawn by `race_extras.cpp`), `light_bake.*` (light along the track, baked into
Scud packs), `bloom.cpp` (Settings > Bloom: the glow chain), `vk_passes.cpp` (the
Vulkan 1.1 path: render passes in place of dynamic rendering; TECHNICAL 17),
`scenery_packs.*` (Scud packs in the window: load / make in the background).

Work from `.pic` snapshots (`--from-3d`), not by running the game to the frame.
The headless tool is the core's `app::headless` (`core/src/core/tools/headless.cpp`); a
Daytona or Scud option or per-frame step goes in Cab603's `cab::Headless`
(`src/games/cab_headless.cpp`), a hook it lacks into `app::HeadlessGame`
(`core/src/core/app/headless.h`), called in the tool's order (recorded runs stay byte-equal).

```
build/cab603_headless --frames 3600 --shot 3600 --gpu 496x384 --dump-3d --out out/x --save out/s --no-sound
build/cab603_headless --from-3d out/x/f03600.pic --gpu 496x384 --variants --out out/y   # _vpN alone, _nocull
build/cab603_headless --make-scenery N / --make-dome                  # Scud course N's pack / the dome pack
build/cab603_headless --scud-course N --gpu 480x270 ... [--drive 3000]   # grafted in memory; test autopilot
ffmpeg -pattern_type glob -i 'DIR/f*.png' -vf "scale=248:192,tile=6x5" -frames:v 1 sheet.png
```

Every other command and `M3_*` debug switch (packs, objects, toys, light,
bloom, shadows, Supermodel captures): skill `video-debug`. A new switch goes there.

- A Scud `.pic` needs `--data data/scudplus` with `--from-3d` (the board's step: else drawn as Daytona's).
- Look at a contact sheet (one image) rather than many pictures.
- Sheet layers 0-1 are the game's, 2-3 the dome's (scene tex0 page bits 20-21).
- A study run's numbers go in TECHNICAL, not into the conversation twice.
- Smooth motion is off in headless runs unless `M3_SMOOTH_T` is set and in
  `--unthrottled`: a look fault seen only in the window may be the smoothing
  (`scene_between`), so compare `M3_SMOOTH_T=0.5` shots against plain ones.
- The attract (PE, SINGLE EEPROM) runs frame for frame with MAME up to ~3600
  (`SHOT_EVERY=10 SHOT_FROM=N` MAME runs, ~2 min for 1000 frames): the best
  place to compare a car, wheel or HUD picture.
- Vulkan is not linked: every `vk*` is volk's pointer, loaded in
  `VkRenderer::init` (or from `use_loader`'s custom driver). Look a function
  up through our `vkGetInstanceProcAddr`, never SDL's (TECHNICAL 17 "volk").
