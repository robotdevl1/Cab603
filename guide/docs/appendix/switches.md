# M3_* switches

Every `M3_*` environment switch in Cab603, by the part of the program that
reads it. Chapter [15c](../15-testing/15c-debugging-tools.md) says what
the kinds are and how they are read; in short:

- A switch is read **once**, when its part starts (never a frame at a
  time: reading the environment is slow on Windows).
- An `M3_NO_*` switch is on when it is **set at all**, even empty
  (`M3_NO_POLL_SKIP=` turns the skip off). Others take a value: a number,
  a frame, a list, a file.
- Most work in both programs, the window `build/cab603` and the headless
  `build/cab603_headless` (chapter [1c](../1-use/1c-headless.md)); a
  **(headless)** mark means that one alone. On the phone, give them to
  the app as `--env NAME=VALUE` (chapter [14b](../14-android/14b-app.md)).
- `F` is a frame number, `T` seconds, `N` a count, `ADDR` and `NODE`
  addresses in hex (a game address is looked at with `core/tools/dev/fn.py`,
  never written into this guide).
- Prints go to the console (stderr for most); run with `2>&1 | grep ...`
  and keep only the lines you want.

None of them is needed to play. They are for finding out, comparing and
testing, and some are old experiments kept because they still answer a
question.

## Try it

The game's mode, printed each time it changes, from power on to the
race (about 13 s on the laptop). In the folder of chapter 1b's import,
with a new save folder:

```sh
mkdir sw && M3_PRINT_MODE=1 ../build/cab603_headless --frames 3000 --save sw --no-sound --out sw/o \
  --press 300:coin,350:start,500-560:start,1200-1260:start,1900-3000:gas 2>&1 | grep '^mode' | tail -6
```

```text
mode 2073 0f 03
mode 2245 0f 04
mode 2246 0f 05
mode 2276 0f 06
mode 2904 10 06
mode 2905 11 06
```

Each line: the frame, the mode, the submode. Mode `0f` is the course's
opening (its submodes 0-5 the "gentlemen" screen, 6 on the cars on the
grid), `11` the race. The same run without the switch prints none of
these lines and runs the same frames: a print changes nothing the game
sees.

## The game's CPU and the recompiler

Chapters [3a](../3-cpu/3a-interpreter.md), [3b](../3-cpu/3b-poll-skip.md),
[4a](../4-recompiler/4a-blocks-to-mir.md),
[4b](../4-recompiler/4b-threads-memory-kept.md).

| Switch | What it does |
|---|---|
| `M3_NO_JIT` | the recompiler off: the interpreter alone (the reference) |
| `M3_JIT_CHECK` | each block run by both, the recompiler's result checked against the interpreter's |
| `M3_JIT_NO_IO` | with `M3_JIT_CHECK`: device accesses only through the interpreter (the check runs each block twice) |
| `M3_NO_JIT_CACHE` | the translated code cache (`cache/<set>/blocks.bin`) not read or written |
| `M3_NO_CODE_CACHE` | the kept machine code (`code-<os>-<arch>.bin`) not used |
| `M3_CODE_CACHE_LOG` | which blocks could not be kept, and why |
| `M3_JIT_WAIT` | (headless) every block compiled before it runs: no interpreter while waiting |
| `M3_JIT_TIMES` | the time of each batch compiled, and of loading the caches |
| `M3_JIT_THREADS=N` | how many compiler threads (default by the machine's threads, up to 4) |
| `M3_JIT_NICE` | the compiler threads below the game's priority |
| `M3_JIT_HOT=N` | how many interpreter runs before a block is asked for (default 8) |
| `M3_JIT_OPT=N` | MIR's optimisation level (default 2) |
| `M3_JIT_DUMP=FILE` | the C of each batch written to that file |
| `M3_JIT_NEVER` | prints each instruction the recompiler has no translation for |
| `M3_JIT_NO_TRIM` | no giving memory back to the system when idle (memory tests) |
| `M3_NO_POLL_SKIP` | the poll-loop skip off (the game's waiting loops run turn by turn) |
| `M3_NO_LOOP_SKIP` | the delay-loop fast path off |
| `M3_POLL_LOG` | each loop met: skipped, skipped at a fixed point, or not pure |
| `M3_POLL_ONLY=ADDR` | only the loop at that head is skipped |
| `M3_SKIP_LOG=N` | each skip printed, from that CPU cycle on |
| `M3_NAN_FROM=F` | (headless; with `M3_NO_JIT`) where float NaNs are born, from frame F |
| `M3_PC_FILE=FILE` | (headless) the game CPU's sampled places written to a file (exactness checks) |
| `M3_CODE_MAP` | (headless) a map of the program's code met as it runs |
| `M3_STATE_AT=F` | (headless) the CPU's registers and timers printed at frame F |
| `M3_REBOOT_AT=F` | (headless) power on again at frame F (the recompiler across a restart) |

## Threads and cores

Chapters [5d](../5-picture/5d-threads.md),
[14c](../14-android/14c-speed-and-heat.md).

| Switch | What it does |
|---|---|
| `M3_GAME_CPU=N` | the game thread kept on that core (Linux and Android) |
| `M3_JIT_CPU=A-B` | the compiler threads on those cores |
| `M3_SCENE_CPU`, `M3_SOUND_CPU`, `M3_MAIN_CPU` | the scene, sound and main (picture) threads, the same way |
| `M3_SCENE_INLINE` | the 3D scene built on the game thread (the old way) |
| `M3_SOUND_INLINE` | the sound boards run on the game thread (MAME comparisons) |
| `M3_PICTURE_MS=N` | at most one picture every N ms (a test of the picture thread's load) |
| `M3_LOG_LATE` | a line when the game thread runs late |

## The board, its memory and devices

Chapters [2a](../2-board/2a-board-map.md), [2b](../2-board/2b-boot.md),
[8c](../8-front-end/8c-eeprom.md).

| Switch | What it does |
|---|---|
| `M3_NO_PATCH` | our program patches not applied |
| `M3_NO_MMAP` | ROM files read into memory instead of mapped |
| `M3_RAM_WATCH=ADDR[,LEN]` | (with `M3_NO_JIT`) who reads and writes those RAM bytes |
| `M3_ROM_WATCH=ADDR,LEN,F` | (with `M3_NO_JIT`) who reads the fixed program ROM in a range, from frame F |
| `M3_DL_WATCH=ADDR` | (with `M3_NO_JIT`) the CPU's writes to a display-list word |
| `M3_CROM_LOG`, `M3_CROM_WHO=F` | the banked ROM's reads (for `core/tools/dev/crom_touch.py`); who reads at frame F |
| `M3_DMA_LOG` | every Real3D DMA and its source |
| `M3_IO_HIST`, `M3_IO_LOG=F-G` | (headless) device accesses counted by page / the I/O board's ports logged |
| `M3_RAM_AT=F,G,..` | (headless) main RAM written to `--out` at those frames |
| `M3_RAM_POKE="F,ADDR,VAL,..;.."` | (headless and the window) 16-bit values into main RAM at frame F (a race made short, say) |
| `M3_LOG_UART` | every read of the main board's serial port |
| `M3_LOG_EEPROM`, `M3_LOG_EEPROM_RAW` | the EEPROM's commands / its pins, bit by bit |
| `M3_BACKUP_POKE="F,OFFSET,VAL,..;.."` | (headless) the same into the backup SRAM, at an offset in `backup.bin` |
| `M3_EEPROM_POKE="I=V,.."` | (headless) bytes of the game's settings record (its check made again) |
| `M3_GAME_SETTINGS="D,M,C"` | (headless) difficulty, game mode and coins written into the EEPROM before power on |
| `M3_NEW_EEPROM` | (headless) a new EEPROM left as the game makes it (link MASTER), not made SINGLE |
| `M3_TILE_WAIT` | (headless) writes to the tile chip take time, as on the real board (off in our games; Scud Race Plus then shows spoilt frames between its screens) |
| `M3_PRINT_MODE` | the game's mode and submode each time they change (Try it above) |

## Sound

Chapter [6a](../6-sound/6a-sound.md).

| Switch | What it does |
|---|---|
| `M3_AUDIO_WAV=FILE` | (window) what reached the sound device, written as a WAV |
| `M3_SOUND_SCAN="SETUP\|11-12"` | (headless) every command `A0 bank n` of those banks on the sound board alone, one after another: those that sound, their peak and length |
| `M3_SOUND_ALONE="CMD\|CMD"` | (headless) the sound board alone: set up after its reset, then those commands; loudness printed |
| `M3_SCSP_LOG` | each key-on of the sound chip |
| `M3_VOICE_LOG=S` | each voice: where in the sample ROM it comes from, its pitch and loudness (a long one every S seconds, 5) |
| `M3_LOG_DSB` | the digital sound boards (Daytona's and Scud's): commands received, stream bytes, loops |
| `M3_DSB_RAM_AT=T` | the digital sound board's RAM written to a file at T seconds |

## The tile layers

Chapter [5a](../5-picture/5a-tile-generator.md).

| Switch | What it does |
|---|---|
| `M3_LAYERS`, `M3_LAYERS_WIDE` | (headless) the tile layers alone (4:3 / wide) |
| `M3_NO_LAYERS` | (headless) the 3D alone |
| `M3_BG=AABBGGRR` | (headless) the 3D alone over one colour |
| `M3_PAL_INDEX` | (headless) the palette index drawn as the colour |
| `M3_PRINT_LINES` | each layer's line-scroll words |
| `M3_PRINT_SCROLL` | the scroll registers and the map itself |
| `M3_PRINT_MASK` | the layer mask's words |
| `M3_MASK_MAME` | the mask's bit order as MAME reads it (compare) |
| `M3_PRINT_SIDES` | the colours counted in the wide sides' picture |
| `M3_PRINT_WRAP` | the colour of what a wrapped map hides and shows at its edges |

## The scene and the renderer

Chapters [5b](../5-picture/5b-scene-walk.md), [5c](../5-picture/5c-vulkan.md),
[5f](../5-picture/5f-modern-look.md). Most are used on a saved scene,
`--from-3d F.pic` (headless).

| Switch | What it does |
|---|---|
| `M3_LIGHTING=0\|1`, `M3_TEX_FILTER=0\|1\|2`, `M3_MSAA=1\|2\|4\|8` | the look: lighting, texture filter, antialiasing (`0 0 1` the arcade's) |
| `M3_WATER_PLAIN` | a game's water pass off, its polygons as the model shader draws them (no game here has one) |
| `M3_BLOOM_STRENGTH`, `M3_BLOOM_SELF`, `M3_BLOOM_LIT` | bloom: its strength, the self-lit brightness it starts at, the lit light beyond white |
| `M3_NO_FOG` | fog off |
| `M3_NO_SPOT` | the Real3D spotlight not drawn |
| `M3_FULL_LIGHT` | every polygon at full light |
| `M3_SUN_MAME` | the sun's direction with MAME's sign |
| `M3_SM_LIGHT=0\|2` | the newer boards' lighting, brighter than white: off / always (default on for Scud, and for Daytona 2 with Full sunlight; headless: `--no-full-sun`) |
| `M3_MICROTEXTURE=0` | the fine grain on near roads and grass not drawn |
| `M3_MIPS=0` | textures read at their full size only, not the game's smaller copies for far ones (Textures: Smooth and Sharp) |
| `M3_VP_LIGHT_FROM=NODE` | every viewport lit as that one |
| `M3_TRANS_LAYERS=0` | the second translucency layer blended whole, as the first |
| `M3_LAYER0_ALL`, `M3_LAYER0_ALPHA=A` | the first translucency layer blended whole / its least alpha kept as nearest |
| `M3_AI_GLASS=0` | the AI cars' original plain glass (Settings > Window glare off does this and weakens the windscreen's shine from inside; headless: `--no-window-glare`) |
| `M3_NO_CULL` | back faces drawn too |
| `M3_DEPTH_STRICT` | the depth test strict (equal depths fail) |
| `M3_NEAR=Z` | the near plane |
| `M3_CLEAR_MAGENTA` | where nothing is drawn shows magenta |
| `M3_ONLY_VP=N`, `M3_DUMP_VP=N` | one viewport alone / its polygon headers printed |
| `M3_HIDE=A-B` | sections in that culling-RAM range not drawn |
| `M3_SKIP_TEX=TEX,..` | polygons with those texture words not drawn |
| `M3_BLUE_MODEL=ADDR` | that model's untextured polygons blue (which model is which) |
| `M3_PICK=X,Y` | (headless) the triangles over a point of the picture, nearest first, and their instance |
| `M3_PRINT_VP`, `M3_PRINT_FRUSTUM` | (headless) the viewports / each viewport's view edges |
| `M3_PRINT_MODELS`, `M3_PRINT_TREE=N`, `M3_PRINT_MATS` | the models drawn / big subtrees / the matrix table's use |
| `M3_PRINT_PATH=NODE`, `M3_PATH_STATIC` | display-list nodes above those static nodes / through static nodes too |
| `M3_PRINT_NODE_WORDS=NODE` | a node's words |
| `M3_PRINT_LOD` | each level-of-detail table met |
| `M3_PRINT_CULL=TEX` | the back-face test of every polygon with that texture word |
| `M3_PRINT_BIG=N` | (headless) instances of at least N vertices |
| `M3_PRINT_VANISH` | (headless) models gone in the next scene, by screen place |
| `M3_PRINT_BLINK=F` | (headless) near cars drawn, then not, counted from frame F |
| `M3_PRINT_DL_POINT=A-B` | (headless) display-list words pointing into that range, when they change |
| `M3_PRINT_REACH` | (headless) how far beyond 4:3 models are still drawn |
| `M3_SECTIONS=FILE`, `M3_SECTIONS_FROM=F` | (headless) the static nodes reached each frame |
| `M3_PRINT_VPL` | every viewport's light and spotlight words each frame |
| `M3_PRINT_SHADOW` | the AI cars' shadow nodes met, and every body's place (one for `M3_PLAYER_CAR`) |
| `M3_PLAYER_CAR=X,Y,Z` | (headless) the player car's place for a saved scene (its shadow) |
| `M3_DRAW_REPEAT=N`, `M3_DRAW_NO_READ`, `M3_DRAW_GAP_MS=N` | (headless) one picture drawn N times, timed; without reading it back; idle between |
| `M3_LOG_GPU_TIME` | the GPU's own time by timestamps, whole and by pass (the window: three lines every 5 s, with how long a picture took from begun to done) |
| `M3_FRAMES_IN_WORK=1` | each picture waits for the one before, as before two were in work |
| `M3_SCALE_3D=P` | the 3D drawn at P percent of the picture's size (25-200), over the setting |
| `M3_HUD_OVER` | `1`: the HUD's 3D, when the 3D is scaled or blurred and anti-aliased, drawn apart and laid on the picture; `0`: over a copy of the picture. Unset: apart on AMD's own driver only |
| `M3_PRINT_HUD_LOTS` | the boxes the HUD's 3D is drawn in at full size, when the 3D is scaled |
| `M3_AO=N` | ambient occlusion's level (0 off, 1 low, 2 medium, 3 high), over the setting |
| `M3_AO_SHOW=1` | the occlusion alone instead of the opaque polygons, white where open (with a level) |
| `M3_AO_RADIUS=R`, `M3_AO_POWER=P` | how far it looks (world units, 2.5) and how dark it gets (2) |
| `M3_MBLUR=N` | motion blur (0 off, 1 low, 2 high), over the setting |
| `M3_MBLUR_SHUTTER=F` | the part of a picture's time it covers (0.5 low, 1 high) |
| `M3_MBLUR_SHOW=1` | each pixel's motion as a colour, grey where still (with a level) |
| `M3_HDR=1` | HDR's 16-bit picture on any screen, and Settings' HDR rows shown |
| `M3_HDR_BOOST=B` | how much further than white self-lit things shine in HDR (0.35) |
| `M3_HDR_SHOW=N` | (with `M3_HDR=1`) a picture taken shows N times white as white |
| `M3_HDR_CHECK=1` | (headless, with `M3_HDR=1`) how much of the picture is past white, and the HDR10 pass against the same sum on the CPU |
| `M3_CRT=N` | the CRT look (0 off, 1 scanlines, 2 colour stripes, 3 Trinitron, 4 JVC), over the setting; headless pictures show it too |
| `M3_CRT_LINES=N`, `M3_CRT_GAPS=N`, `M3_CRT_CURVE=N` | its lines (0 by itself), gaps (0 thin, 1 normal, 2 thick) and curve (0 off, 1 slight, 2 full), over the settings |
| `M3_CRT_SCREEN=WxH` | (headless, with `M3_CRT`) the `--gpu` picture shown with the look on a screen of that size |
| `M3_PRINT_SHADOW_MAP=1` | the live shadows' map: how many models cast, its width, the sun |
| `M3_SHADOW_STRENGTH=S` | how much of the light a live shadow takes (0-1, 0.5) |
| `M3_SHADOW_CONTACT=C` | the same right under a car (0-1, 0.8; 0: no patch there) |
| `M3_REFLECT_SHOW=1` | the cars' reflections alone, in place of their paint (headless: with `--reflections`) |
| `M3_REFLECT_AMOUNT=A` | how strong the reflections are (1) |
| `M3_WET_SHOW=N` | (headless: with `--wet-road`) 1 what the wet road mirrors, alone; 2 what counts as road |
| `M3_WET_AMOUNT=A` | how wet the road is (0-1, 1) |
| `M3_SPLIT_3D=1` | the 3D's pass ended and taken up again after the opaque polygons, as an effect that reads the depth would (the picture must stay the same) |
| `M3_VK11` | the Vulkan 1.1 path on a 1.3 GPU |
| `M3_VK_DRIVER=lib.so` | (headless) that Vulkan driver opened directly, no loader (a desktop ICD, or an Android HAL driver such as Turnip): a custom driver timed from adb's shell |
| `M3_GPU_DRIVER_DIRECT=1` | (Android app, `--env`) the chosen custom GPU driver opened directly (`dlopen`), not through libadrenotools: a test of that fallback |
| `M3_GPU_CPU` | a software (CPU) Vulkan device preferred |

## Smooth motion

Chapter [5e](../5-picture/5e-smoothing.md).

| Switch | What it does |
|---|---|
| `M3_NO_SMOOTH` | (window) pictures drawn only when the board makes a frame |
| `M3_SMOOTH_T=0.5` | (headless) every shot drawn that far between two scenes |
| `M3_PRINT_SMOOTH`, `M3_PRINT_SMOOTH_T` | the instances matched, motion blur's movers and sparks / the window's fractions |
| `M3_PRINT_SMOOTH_VP=N`, `M3_PRINT_SMOOTH_FAR` | one viewport's matches / pairs that move further than the camera |
| `M3_SMOOTH_NO_REMATCH`, `M3_SMOOTH_NO_BORROW`, `M3_SMOOTH_IN_TURN`, `M3_SMOOTH_NO_NEAR`, `M3_SMOOTH_NO_STEADY`, `M3_SMOOTH_NO_PLACE`, `M3_SMOOTH_SLIDE=N` | the matching rule's older or other forms, kept to compare |

## Widescreen and the HUD

Chapters [9a](../9-widescreen/9a-widescreen.md),
[9b](../9-widescreen/9b-case-studies.md).

| Switch | What it does |
|---|---|
| `M3_NO_SPREAD` | (headless) the HUD left where the arcade draws it |
| `M3_PRINT_SPREAD` | each HUD viewport's extent and shift |
| `M3_MAX_ASPECT=A` | (headless) the widest picture allowed |
| `M3_ZOOM=Z` | (headless) the picture's zoom |

## The dome, scenery packs and light bake

Chapters [10a](../10-dome/10a-dome.md),
[12c](../12-scud/12c-scenery-packs.md). The "pack run" is
`--make-scenery N` (headless): Scud Race run alone to record a course.

| Switch | What it does |
|---|---|
| `M3_PRINT_DOME` | the dome's playhead and samples as drawn |
| `M3_DOME_ALL` | every recorded section drawn, none chosen |
| `M3_DOME_KEEP=A-B,..`, `M3_DOME_DROP=A-B,..` | in CHALLENGE in the dome: more of Power Edition's sections kept / of the dome's nodes left out |
| `M3_CHALLENGE=1` | (headless, `--from-3d`) the picture is of a CHALLENGE race |
| `M3_RECORD_TEST[=pe\|scud]` | (headless) a recording tried and printed, with its lighting |
| `M3_PACK_MAKERS=N` | (window) how many Scud packs are made at once |
| `M3_PACK_IN=FILE`, `M3_PACK_OUT=FILE` | (headless) read / write another pack file (the cache untouched) |
| `M3_PACK_DUMP=N`, `M3_PACK_DUMP_AT=F-G` | pack run: its 3D memories every N frames / at those frames |
| `M3_PACK_LAST=F` | pack run: stop at frame F |
| `M3_PACK_RAM_AT=F,..`, `M3_PACK_POKE=F,ADDR,VAL` | pack run: RAM at frames / words written at frame F |
| `M3_STEER_EVERY=N`, `M3_STEER_SIGN` | pack run: its steering printed / turned round |
| `M3_NO_PIT_RUN` | pack run: the racing line only, no run through the pits |
| `M3_SPECIAL_RUNS=N`, `M3_SPECIAL_ONLY=K` | how many special-car runs at once / one alone |
| `M3_PRINT_SPECIAL_CAM`, `M3_PRINT_SPECIAL_NEW`, `M3_PRINT_SPECIAL_MEM` | a special run's camera / new objects / memories against the race run's |
| `M3_PRINT_OBJECTS`, `M3_OBJ_CARS=N` | objects outside the known ranges, by node and place |
| `M3_PRINT_OBJ_NODE=NODE`, `M3_PRINT_OBJ_RANGE=A-B` | a node's objects / a range's, each frame |
| `M3_OBJ_HIDE=A-B`, `M3_SEC_HIDE=A-B` | those nodes' objects / moving sections not drawn |
| `M3_PRINT_NODE=NODE`, `M3_PRINT_NEAR=X,Z,R` | a node's objects / objects near a place |
| `M3_PRINT_SECTION_RANGE=A-B` | sections of those nodes reached |
| `M3_PRINT_SAMPLES=F-G:N` | each sample's camera and objects on load |
| `M3_PRINT_REC_LIGHT`, `M3_REC_KEEP_ANIMATED` | each viewport's recorded sun / an animated light not passed over |
| `M3_PRINT_FLIPBOOK`, `M3_NO_FLIPBOOK`, `M3_NO_FLIPBOOK_FILL` | flipbook objects (one frame drawn at a time) counted / the rule off / holes left |
| `M3_DOME_REACH=N` | the dome's and Scud's courses' still pieces from the places up to N units further than the nearest (200; 0: the 12 nearest alone) |
| `M3_NO_RINGS=1` | the dome's waterfalls, and Scud's water, flags and turning signs, by the playhead, not by their own clock |
| `M3_NO_EARLY_FILL=1` | the dome's roof as recorded: its closed panels left out, and the roof closing, where the recording's rolling start has it so |
| `M3_NO_BLINK` | blinking nodes' rule off |
| `M3_PRINT_TILE=L,C,R,W,H` | pack run: frames where that block of a tile map changes |
| `M3_HIT_ART_RAW=FILE` | the tank's hit-row art as recorded, raw |
| `M3_PRINT_PINS` | the bowling pins' objects as recorded |
| `M3_PRINT_TRACK` | the cat's and rat's track |
| `M3_PRINT_TOYS`, `M3_PRINT_TOYS_WHY` | the special cars' recorded parts (and why) / each one drawn |
| `M3_PE_LIGHT` | a Scud pack drawn with Daytona's lighting (compare) |
| `M3_PRINT_BAKE=1\|2\|3`, `M3_BAKE_SKY=N`, `M3_BAKE_UP` | the light bake: summary / probes / what covers them; sky rays; which way is up |
| `M3_PRINT_PROBE`, `M3_PROBE_FLOOR`, `M3_PROBE_FILL` | each car's light along the track; the bake's floor and fill (tuning) |
| `M3_PRINT_FLAMES`, `M3_FLAME_R`, `M3_FLAME_I`, `M3_FLAME_MAX`, `M3_FLAME_AHEAD` | the torches as point lights: listed; reach, strength, most at once, how far ahead of the eye "nearest" is measured from |

## The Scud graft, special cars and the autopilot

Chapters [12b](../12-scud/12b-graft.md), [12e](../12-scud/12e-race.md),
[12f](../12-scud/12f-super-beginner.md),
[12g](../12-scud/12g-special-cars.md), [1c](../1-use/1c-headless.md)
(`--drive`).

| Switch | What it does |
|---|---|
| `M3_SCUD_COURSE=N`, `M3_MIRROR` | (window) a fixed Scud course at Daytona's select / mirrored |
| `M3_AI_DAMAGE=N` | percent of contact damage an AI car keeps on a Scud course (default 25) |
| `M3_AI_LAT`, `M3_AI_COAST`, `M3_PRINT_AI_FIT` | (off by default) AI target speeds capped by cornering |
| `M3_AI_TOP`, `M3_AI_SCALE`, `M3_AI_GAIN`, `M3_AI_HOLD`, `M3_AI_TAIL` | the AI speed rule's numbers, tried in place of its table (tuning) |
| `M3_PRINT_BOARD` | the lap board: its pieces and Daytona's count |
| `M3_PRINT_SPECIAL` | the car select every 10 frames: cursor, START, the special chosen |
| `M3_PRINT_STAFF=1` | the staff roll on a Scud course: its camera keys raised over the road or moved across it, rivals moved out of a camera's way, a shot never recorded and the one shown in its place |
| `M3_PRINT_SHELL`, `M3_HIT_FLAT` | the specials' boosts, shells and hits / one reach for every car |
| `M3_PRINT_LANE` | a Scud course's pit lane (its middle, ground quads, walls) when grafted; after GOAL!, when the car is taken into the lane or held off a wall |
| `M3_PRINT_BOWLING=1\|N`, `M3_NO_BOWLING`, `M3_BOWLING_KNOCK` | the bowling pins: each ball / off / every pin knocked over |
| `M3_PRINT_SIGNS=1\|N`, `M3_NO_SIGNS` | Scud's roadside signs: each one hit and come to rest / the loose ones every N frames; (headless) the pack's recorded signs, as before |
| `M3_NO_TOYS` | (headless) Daytona's own AI cars, no special-car looks |
| `M3_PRINT_PLAYER_TOY`, `M3_PRINT_TOY_NEAR`, `M3_PRINT_TOY_WORDS` | the player's special car in view / nodes near it / its parts' words |
| `M3_PRINT_TOY_SIZE`, `M3_PRINT_TOY_YAW`, `M3_PRINT_TOY_BODY` | each special's size / its turn and place / which node is its body |
| `M3_PRINT_CLOSE` | (headless) pairs of cars close together, by frame |
| `M3_DRIVE_EVERY=N` | (headless) the autopilot's report every N frames |
| `M3_RACE_GRIP=G`, `M3_RACE_BANK=B`, `M3_RACE_BRAKE=A`, `M3_RACE_MARGIN=U` | the racing driver's (`--race`) limits: grip on the flat, what a banked road adds, braking, how far from the road's edges |
| `M3_RACE_AHEAD`, `M3_RACE_AHEAD_V`, `M3_RACE_GAIN`, `M3_RACE_FORCE`, `M3_RACE_LOCK`, `M3_RACE_ROOM`, `M3_RACE_BESIDE` | its steering and the room it leaves other cars (`racer.h`) |
| `M3_RACE_LOG=FILE` | (headless) the player's race, a line a frame, for `tools/dev/race_report.py` |
| `M3_RACE_DUMP=FILE` | (headless) the course's AI lines and road edges as text |
| `M3_SCUD_COUNTRY=N` | (headless, `--course-pictures`) Scud's cards from a cabinet of that country (2: export, in English) |
| `M3_DRIVE_OFFSET=D`, `M3_DRIVE_GAIN`, `M3_DRIVE_SIGN` | (headless) aim D units beside the line; the steering's gain and sign |
| `M3_DRIVE_STATE`, `M3_CARS=N`, `M3_CAR_STRIDE` | (headless) wheel surfaces and the AI cars; how many, how far apart in RAM |
| `M3_DRIVE_WHEELS=N`, `M3_DRIVE_FORCES=N`, `M3_DRIVE_SLIP` | (headless) a car's wheels and wall touch / its force terms / the player's slip |
| `M3_DRIVE_SPRINGS=1` | (headless) the player's body over the road, its nose and roll off the road's plane, each spring's travel, force and flags |
| `M3_NO_FAR_CARS=1` | Daytona's own rule for far cars (four models by distance, fewer in traffic, none past 240 units or where the course's table hides them) |
| `M3_FAR_CARS=N` | far cars drawn up to N units (800) |
| `M3_BODY_HOLD_FROM=F` | the body held to Scud's roads only from frame F (a huge F: never) |
| `M3_DRIVE_PUSH=F-G:V` | (headless) speed added each frame (a boost tried) |
| `M3_DRIVE_VIA='x,z;x,z'`, `M3_DRIVE_VIA_FROM=F` | (headless) a detour through those points (a pit lane) |
| `M3_DRIVE_LOG=FILE` | (headless) the steering timeline, for MAME's `drive_replay.lua` |

## Controls, force and the drive board

Chapters [7a](../7-controls/7a-inputs.md),
[7b](../7-controls/7b-drive-board.md).

| Switch | What it does |
|---|---|
| `M3_LOG_PAD` | pads and wheels: what came in, how it was bound |
| `M3_LOG_FORCE` | force feedback sent to the wheel or pad |
| `M3_PRINT_DRIVE` | the drive board's motor decoded each frame it changes |
| `M3_DRIVEBOARD_LOG=1\|2` | its port writes (changes / all) |
| `M3_DRIVE_REPLY` | its replies to the game |

## Menus, the window's scripts and pictures

Chapters [8a](../8-front-end/8a-menus.md),
[8b](../8-front-end/8b-arcade-look.md).

| Switch | What it does |
|---|---|
| `M3_UI_SCRIPT="T:Key,T-U:Key,.."` | keys pressed in the window by its clock (T-U held); `Mouse+40-25` moves the mouse, `MouseLeft` / `MouseRight` its buttons |
| `M3_UI_SHOTS="T,.."` | pictures of the window at those times (to `--shot-dir`) |
| `M3_UI_SHOTS_ROMS=T`, `M3_UI_SHOTS_PREPARE=T,..` | the first start's ROMs screen / the PREPARE screen, pictured |
| `M3_ROMS_DROP="T:FILE"` | files dropped on the ROMs screen at T |
| `M3_UI_ASK` | the menus' question box in the game's own look |
| `M3_LOG_TITLE`, `M3_TITLE_FRAME=N` | the attract's title picture: which frame / take another |

## Linked play

Chapter [11a](../11-linked-play/11a-linked-play.md).

| Switch | What it does |
|---|---|
| `M3_LOG_BEACON` | the beacon packets and the port's bind |
| `M3_LINK_VERSION=X` | claim version X in the hello and beacon (a mismatch test) |
| `M3_LOG_COMM` | the comm board's registers |
| `M3_LINK_SIM` | the comm board simulated without a network (study) |

## Headless runs in general

Chapter [1c](../1-use/1c-headless.md).

| Switch | What it does |
|---|---|
| `M3_PROGRESS=N` | a line every N frames |
