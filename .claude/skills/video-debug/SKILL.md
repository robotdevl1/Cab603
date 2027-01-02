---
name: video-debug
description: The headless renderer's commands and M3_* debug switches for the picture, the dome, Scud packs (make, dump, objects, toys, bowling), the autopilot, lighting, bloom, shadows and Supermodel captures. Use when testing or debugging anything in core/src/core/video/ or a Scud graft with cab603_headless.
---
# Renderer and scenery: commands and debug switches (TECHNICAL 5, 11, 12, 15)

Work from `.pic` snapshots (`--from-3d`), not by running the game to the frame.
Every switch below is read once (never `getenv` per frame). Add a new one here
when it is made, and to the guide's `guide/docs/appendix/switches.md` (every
switch, by part; one gone: out of both).

```
build/cab603_headless --frames 3600 --shot 3600 --gpu 496x384 --dump-3d --out out/x --save out/s --no-sound
build/cab603_headless --from-3d out/x/f03600.pic --gpu 496x384 --variants --out out/y   # _vpN alone, _nocull
M3_LIGHTING=0|1 M3_TEX_FILTER=0|1|2 M3_MSAA=1|2|4|8 ... --from-3d F.pic --gpu 992x768   # the look (0 0 1 = arcade)
M3_DRAW_REPEAT=40 ... --from-3d F.pic --gpu 1920x1080 --wide      # ms a picture (GPU cost); M3_DRAW_NO_READ=1: without the read backs
M3_LOG_GPU_TIME=1 M3_DRAW_REPEAT=40 M3_DRAW_NO_READ=1 ...           # + the GPU's own time by timestamps, whole and by pass; M3_DRAW_GAP_MS=N: N ms idle after each picture
M3_FRAMES_IN_WORK=1 ...                                             # each picture waits for the one before (core TECHNICAL 5l); 2 is the default
M3_LOG_GPU_TIME=1 build/cab603 ... (app: --env M3_LOG_GPU_TIME=1)   # the window: a line every 5 s (GPU ms of the draw and the blit, the CPU's waits, recording, sheet uploads; TECHNICAL 17 "Phase 5c")
M3_SCALE_3D=67 ...                                                # the 3D at 67% (25-200), HUD full size (core TECHNICAL 5i); M3_PRINT_HUD_LOTS=1: the HUD 3D's boxes
M3_AO=0..3 [M3_AO_SHOW=1] [M3_AO_RADIUS=2.5] [M3_AO_POWER=2] ...    # ambient occlusion's level over the setting (core TECHNICAL 5j); SHOW: it alone, white where open
M3_HDR=1 M3_HDR_CHECK=1 [M3_HDR_BOOST=0.35] [M3_HDR_SHOW=2.5] ...     # HDR's 16-bit picture (core TECHNICAL 5m): how much is past white, the HDR10 pass checked; SHOW: N times white shown as white
M3_CRT=1..4 [M3_CRT_LINES=240 M3_CRT_GAPS=0..2 M3_CRT_CURVE=0..2] [M3_CRT_SCREEN=3840x2160 ... --gpu 682x384 --wide]     # the CRT look in headless pictures (a low picture on a 4K screen), and over the window's settings (core TECHNICAL 5p)
--live-shadows 1|2 [M3_PRINT_SHADOW_MAP=1] [M3_SHADOW_STRENGTH=0.5] [M3_SHADOW_CONTACT=0.8] ...   # the cars' live shadows (core TECHNICAL 5k); a .pic lacks the player's place (M3_PLAYER_CAR=X,Y,Z)
--reflections [M3_REFLECT_SHOW=1] [M3_REFLECT_AMOUNT=1] ...          # the cars' reflections (core TECHNICAL 5s); SHOW: they alone; a .pic needs M3_PLAYER_CAR for the player's
--headlights ...                                                  # the cars' lamps in the dark of a Scud course (core TECHNICAL 5v); needs a run (the cars' places come from RAM)
--wet-road [M3_WET_SHOW=1|2] [M3_WET_AMOUNT=1] ...                  # the wet road (core TECHNICAL 5u); SHOW: 1 the reflection alone, 2 the ground; a .pic needs M3_PLAYER_CAR for the player's
--motion-blur 1|2 [M3_MBLUR_SHOW=1] [M3_MBLUR_SHUTTER=F] ...       # motion blur (core TECHNICAL 5t); SHOW: the motion as colours; needs a run, not a .pic (the picture before)
M3_SPLIT_3D=1 ...                                                 # the 3D's pass broken at "opaque done" (depth readable, then back): must change no byte (core TECHNICAL 5h)
M3_VK11=1 ...                                                     # the Vulkan 1.1 path (render passes) on a 1.3 GPU (TECHNICAL 17)
VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation [VK_LAYER_VALIDATE_SYNC=1] ...   # Vulkan's checks (installed); clean except layer.frag's unused glow (TECHNICAL 17)
M3_LAYERS=1 / M3_LAYERS_WIDE=1 ... --from-3d F.pic [--wide]       # tile layers alone
M3_PAL_INDEX=1 M3_LAYERS=1 ... --from-3d F.pic                   # layers with palette index n as colour (R,G,B 5 bits each)
M3_PRINT_SIDES / M3_PRINT_FRUSTUM / M3_PRINT_SPREAD / M3_PRINT_VP=1  # debug prints (SPREAD: also each HUD viewport's extent and shift)
M3_NO_SPREAD=1 ... --wide                                         # headless: the HUD left where the arcade draws it
M3_SMOOTH_T=0.5 ... --shot F                                      # smoothing half way (M3_PRINT_SMOOTH)
M3_SMOOTH_T=0.5 M3_PRINT_SMOOTH_VP=8 [M3_SMOOTH_NO_REMATCH=1] ... --shot F   # one viewport's instances: matched, turned (place only), camera motion; NO_REMATCH: repeated keys by screen place only (before 2026-12-14; TECHNICAL 5b "the player car's wheels swapped")
M3_SMOOTH_T=0.5 M3_PRINT_SMOOTH_FAR=1 [M3_SMOOTH_IN_TURN=1] [M3_SMOOTH_SLIDE=12] ...   # pairs' move in the world beyond the camera's (>1; over SLIDE unpaired: flipbook flames); IN_TURN: one key matched in order, not nearest place; M3_SMOOTH_NO_BORROW=1: the cars' pairs unchecked (before 2026-12-22; far cars warp)
M3_TRANS_LAYERS=0 ... --from-3d F.pic                            # translucency layer 1 (word 6 bit 17) blended whole as layer 0 (default: its nearest only, as the board; TECHNICAL 5 "Translucency layers")
M3_LAYER0_ALL=1 / M3_LAYER0_ALPHA=0.75 ... --from-3d F.pic           # layer 0 blended whole (before 2026-12-14) / the least alpha of a layer-0 texel kept as its nearest (TECHNICAL 5 "Translucency layers: layer 0 too")
M3_PRINT_OBJ_NODE=32de8 ... --scenery N --from-3d F.pic           # a pack's objects of that node chosen here (s still / m moving, places)
M3_PATH_STATIC=1 M3_PRINT_PATH=32de0 ...                           # M3_PRINT_PATH through static nodes too
M3_PRINT_VANISH=1 ... --gpu 496x384                               # models gone next scene, by screen x
M3_PRINT_MODELS=1 / M3_PRINT_TREE=40 / M3_PRINT_MATS=1 ... --from-3d F.pic   # models (with node, pack or own, rows, place), big subtrees, matrix-table use
M3_HIDE=90000-c0000 ... --from-3d F.pic                           # sections in culling RAM ranges not drawn
M3_PRINT_BIG=60 ... --from-3d F.pic                              # instances of at least N vertices (cars ~1700; per viewport, key, place)
M3_PRINT_BLINK=3000 build/cab603_headless ...                         # PE: near cars drawn, then not for 1-5 frames (LOD byte +0x108, the section test); totals per 1000 frames
M3_PICK=244,185 ... --from-3d F.pic                               # triangles over a 496x384 point (y down), nearest first; their instance (key, place, depth range, matrix rows)
M3_AI_GLASS=0 / M3_PRINT_LOD=1 ... --from-3d F.pic                 # the AI cars' original plain glass (TECHNICAL 5 "The AI cars' windows") / each Real3D LOD table met
M3_PRINT_CULL=d838 ... --from-3d F.pic                            # the back-face test of every polygon with that tex0 (header, node, normal, vertices, dot; a pack's tex0 has page bits 0x200000)
M3_SECTIONS=out/s.txt M3_SECTIONS_FROM=3050 ... --gpu 248x192     # static nodes reached each frame (also with --from-3d: that frame's)
build/cab603_headless --make-dome                                     # dome pack (~50 s) -> cache/daytona2/dome.bin
M3_PACK_MAKERS=2 build/cab603 ...                                     # the window makes that many Scud packs at once (default: hardware threads / 4, 1-3)
build/cab603_headless --make-scenery N                                # Scud course N's scenery (~45 s) -> cache/scudplus/sceneryN.bin
build/cab603_headless --data out/graftN/dayto2pe --scenery N ...      # a grafted Scud course raced in its own scenery (TECHNICAL 15)
build/cab603_headless --scud-course N --gpu 480x270 ...               # the same, grafted in memory at PE's course select (the program's graft); --scud-course-off F: our select off from frame F (later selects Daytona's own); --mirror: that race mirrored (Scud's "reverse": picture flipped, steering turned round)
build/cab603_headless ... --drive 3000                                # test autopilot: steers player 1 along AI line 0 (laps on any course; M3_DRIVE_EVERY=N prints position, speed, lap, pit phase car +0xF4D, box +0xF4C; gas is the --press script's: hold it to the end, e.g. 2900-10000:gas)
M3_DRIVE_OFFSET=-10 M3_DRIVE_STATE=1 ... --drive 3000                   # aim 10 units left of the line (off the road; also the pack runs' steering); STATE: wheel surface bits, AI cars
M3_CARS=40 M3_DRIVE_STATE=1 M3_DRIVE_EVERY=5 ... --drive 3000     # each AI car: place, +0 flags, +34 speed (units/frame), st steer, aim point, lim, seg, pt, mode, off (TECHNICAL 15 "AI cars at EXPERT's last corner"); hits = +34 down >0.2 in 5 frames
M3_AI_DAMAGE=N ... --scud-course N                               # percent of contact damage an AI car keeps on a Scud course (default 25, 100 the program's; the report's dmg = car +0x352; TECHNICAL 15 "AI cars smoking on EXPERT")
M3_RAM_AT=F,G,.. build/cab603_headless ...                            # main RAM at those frames -> --out/ramFFFFF.bin (any run; M3_PACK_RAM_AT is the pack run's)
M3_RAM_POKE="F,ADDR,VAL,..;F2,.." build/cab603_headless ...           # 16-bit values (hex) into main RAM at frame F (e.g. 3300,105016,2: the race 2 laps)
M3_DRIVE_WHEELS=0 M3_DRIVE_EVERY=1 ... --drive 3000                        # car N's wheels and quads, its wall touch (+48 heading, +1ec, +b7 hit time) and the body's wall line (normal, corner; TECHNICAL 15 "MEDIUM's spin at the wall")
M3_DRIVE_PUSH=3620-3790:0.0025 M3_DRIVE_EVERY=20 ... --drive 3000      # add 0.0025 a frame to the player's speed (and its velocity +0x78, scaled) from 3620 to 3790: the rocket's push tried (TECHNICAL 15 "The specials in Daytona's terms")
M3_DRIVE_SPRINGS=1 M3_DRIVE_EVERY=1 ... --drive 3000                      # the player's body over the road, nose / roll off its plane, the four springs; M3_BODY_HOLD_FROM=F: the graft's hold_body only from frame F (TECHNICAL 15 "The cars lift over Scud's bumps")
M3_DRIVE_SLIP=1 M3_DRIVE_EVERY=10 M3_DRIVE_LOG=F ... --drive 3000   # the player's car word +4 (0x00030000 the Hornet), steer +0x8A, front / rear slip +0x18C / +0x18E, speed; F the steering timeline for MAME's drive_replay.lua (TECHNICAL 15 "The Hornet's handling")
M3_DRIVE_EVERY=25 M3_DRIVE_VIA='x,z;x,z' M3_DRIVE_VIA_FROM=F ... --scud-course N --drive 3000   # a detour into a pit lane (routes per course: TECHNICAL 15 "The pit mends the car"); the drive line: pit phase, box, dmg (+0x352), stage and the player's damage bytes 0x19814D-F
M3_PRINT_BOARD=1 build/cab603_headless --scud-course 2 --gpu ... --drive 3000   # BEGINNER NIGHT's LED lap board: its recorded pieces in the pack, the instances added, Daytona's count as it changes (TECHNICAL 15 "The lap board follows Daytona's laps")
M3_PRINT_DL_POINT=37a00-37c00 build/cab603_headless --data data/scudplus ...   # display-list words pointing into those culling words, printed when they change (which models a per-frame node shows)
M3_SOUND_SCAN="a0 00 02|11-12" build/cab603_headless --data data/scudplus --out X   # every command of those banks: which sound, how long (core TECHNICAL 6)
M3_SOUND_ALONE="a0 00 02|a0 12 18" build/cab603_headless --data data/scudplus --seconds 4 --out X --wav X/a.wav   # the sound board alone: set-up after its reset, then the commands at 1.75 s; RMS printed (Scud's horn here)
M3_PRINT_SHELL=1 ... --scud-course 4 --drive 3000 --press 1300:coin,1400:start,1500-2100:start,1500-2100:a0=80,2900-7000:gas,3400-3403:start   # SB's specials (wheel 00 bus, 80 tank, b0 cat, ff rocket at the car select): boosts, shells (place every 10 frames, nearest pass, hits), horn / meow; the bus's / cat's repeats while held print "(held)"
M3_HIT_FLAT=1 ...                                                 # the shell's reach 2 for every car (before bug 17; Scud's by toy kind otherwise)
M3_PRINT_LANE=1 M3_DRIVE_OFFSET=-25 M3_RAM_POKE=3700,105016,1 ... --scud-course 2 --drive 3000 --press P   # the pit lane printed at the graft; after GOAL!: 'lane finish' (kept in the lane) / 'wall hold on|off' (held off a wall by the pit); BN's apron finish (TECHNICAL 15 "After the finish beside BEGINNER NIGHT's pit")
M3_AI_LAT=0.016 [M3_AI_COAST=0.0026] M3_PRINT_AI_FIT=1 ...        # (off by default) the graft's AI target speeds capped by cornering (program and scud_course.py alike)
M3_SCUD_COURSE=N build/cab603 ...                                     # the window: pack N loaded at the car select (made first if missing: scenery_packs.*)
build/cab603_headless --scud-graft N out/gN.bin                       # the program's graft written; cmp with scud_course.py's
build/cab603_headless --dome --frames 6600 --gpu 496x384 ...          # PE BEGINNER in the dome
build/cab603_headless --dome-outdoor ... --press ...,1600-1930:view   # outdoor default; VIEW at the select flips it
M3_PRINT_DOME (also SB's sky scroll: `dome sky`) / M3_DOME_ALL / M3_RECORD_TEST[=pe|scud]  # dome debug (RECORD_TEST also prints the recorded lighting)
M3_PACK_DUMP=200 M3_PACK_OUT=/tmp/x.bin build/cab603_headless --make-scenery N --out out/cN   # the pack run's 3D memories every 200 frames (cache untouched)
M3_PACK_DUMP=1 M3_PACK_DUMP_AT=7060 M3_PACK_OUT=out/x.bin build/cab603_headless --make-scenery N --out D   # one frame of the pack run (sample s ~ frame 2600+s)
M3_PACK_DUMP=4 M3_PACK_DUMP_AT=4180-4220 ... --make-scenery N --out D   # every 4th frame from 4180 to 4220
M3_PRINT_SAMPLES=3940-4060:3 ... --scenery N --from-3d F.pic         # on load: each pack sample's camera and objects (moving / still) in that range (M3_PRINT_DOME: the playhead and how far its camera is)
M3_PRINT_FLIPBOOK=1 / M3_NO_FLIPBOOK=1 ... --scenery N --from-3d F.pic   # flipbook frames (waterfalls, banners: drawn one a frame) counted / the rule off
M3_CHALLENGE=1 M3_DOME_KEEP=LO-HI,.. M3_DOME_DROP=LO-HI,.. ... --dome --from-3d F.pic   # CHALLENGE in the dome: more of PE's sections kept (roots) / the dome's nodes left out (any depth; TECHNICAL 12 "CHALLENGE in the dome")
M3_DOME_REACH=0 / M3_NO_RINGS=1 ... --dome (or --scud-course N)    # still pieces from the 12 nearest samples alone / the waterfalls by the playhead (TECHNICAL 12, 15)
M3_NO_EARLY_FILL=1 ... --dome --from-3d F.pic                     # the dome's roof panels as recorded: none near the rolling start's samples (TECHNICAL 12 \"The roof's panels\")
M3_NO_BLINK=1 ... --scenery N --from-3d F.pic                      # blinking nodes' rule off (LED boards, airport lights; M3_PRINT_FLIPBOOK lists them with their period; the sea's culled edges are not blinks: floor 8)
M3_PRINT_SIGNS=1|N M3_NO_SIGNS=1 M3_DRIVE_OFFSET=-7 build/cab603_headless --scud-course 2 --drive 3000 ...   # Scud's roadside signs (scud_signs.*): hits, rests / a trace; offsets that hit: 15, 9, -7, -7 on courses 0-3 (BN near 3855)
M3_PRINT_BOWLING=1|N M3_NO_BOWLING=1 build/cab603_headless --scud-course 4 --drive 3000 ...   # SB's bowling pins (scud_bowling.*): each ball / a trace every N frames / off
M3_PRINT_DRIVE=1 M3_DRIVEBOARD_LOG=1|2 M3_DRIVE_REPLY=1 build/cab603_headless ... --drive 3000   # the drive board: its motor decoded each frame it changes (torque + right, gain, centring, shaker) / its port writes (changes / all) / its replies to the game (TECHNICAL 9c2, 9c3); the board alone: core/tools/dev/drive_probe.cpp
M3_PACK_RAM_AT=F,.. M3_PRINT_NODE=4a518 M3_PRINT_NEAR=X,Z,R M3_PACK_POKE=F,ADDR,VAL,.. build/cab603_headless --make-scenery N --out D   # pack run: RAM at frames; a node's objects; objects near a place (+matrices); RAM words written at frame F
M3_PRINT_SECTION_RANGE=4c300-4c440 M3_PACK_OUT=F build/cab603_headless --make-scenery N   # pack run: sections of those nodes reached, every 10 frames (bug 19: Scud's pit wheels 0x4c3ea-0x4c408)
M3_PRINT_TILE=1,1,32,9,9 build/cab603_headless --make-scenery 4 2>&1 | tr '\r' '\n' | grep tiles   # pack run: frames where that tile-map block (layer, col, row, cols, rows) changes (SB's pin map)
M3_SPECIAL_ONLY=2 M3_PRINT_TILE=0,17,43,28,4 build/cab603_headless --make-scenery 4 ...   # the same on a special's own run (the tank's hit row)
M3_SPECIAL_ONLY=2 M3_HIT_ART_RAW=F build/cab603_headless --make-scenery 4   # the tank's hit row art as recorded, raw RGBA (224 x 32, then ten 16 x 24 digits)
M3_BOWLING_KNOCK=1 ...   # every pin kicked over as it lands (a strike: the message, the STRIKE letters)
M3_PRINT_OBJECTS=1 build/cab603_headless --make-scenery N             # Scud's objects outside the ranges: counts, by node, moving / still, each node's x/y/z range + frames + near cars ("where"; M3_OBJ_CARS=N car blocks)
M3_PRINT_TOYS=1 [M3_PRINT_TOYS_WHY=1] build/cab603_headless --make-scenery 4   # SB's toys recorded: each kind's parts (why: cars near the camera, their parts); in a race: each toy drawn
M3_PRINT_PATH=4a000 ... --from-3d F.pic                           # display-list nodes above static nodes 4a000-4c000; depth-2 nodes' own (world) matrices; lists' entries
M3_PRINT_STAFF=1 M3_RAM_POKE=3700,105016,2,501118,1,50111a,1,106232,1 ... --scud-course N --drive 2900   # a won two-lap race: the staff roll (the window too, with M3_SCUD_COURSE=N); its camera keys raised or moved, rivals moved aside (TECHNICAL 15 "The win animation on a Scud course")
M3_PRINT_TOY_SIZE=1 build/cab603_headless --scud-course 4 --drive 3000 --gpu 124x96 --shot-every 50 ...   # each toy kind's extents in its car's axes
M3_PRINT_CLOSE=1 build/cab603_headless --scud-course 4 --drive 3000 ... | grep ^close   # pairs of cars within 2.5 of each other, by frame (AI cars overlap in Daytona too)
M3_NO_TOYS=1 build/cab603_headless --scud-course 4 ...                # SB with Daytona's own AI cars (headless)
build/cab603_headless --scud-course 4 --drive 3000 --press 1300:coin,1400:start,1500-2100:a0=b0,1500-2100:start,1900-1910:gas,2900-3800:gas ...   # SB special: START held through PE's car select; a0 00 EASY bus, 80 NORMAL tank, b0 HARD cat, ff SPECIAL rocket
M3_PRINT_SPECIAL=1 build/cab603_headless|cab603 ...                         # PE's select every 10 frames in mode 0x0d: step, phase 0x500337, cursor 0x500340, START, the special chosen
M3_PRINT_MODE=1 build/cab603_headless ...                             # PE's game mode / submode (0x105005 / 0x105006) each time they change (0x0f 0-5: the GENTLEMEN screen, 6 on: the race)
M3_SPECIAL_ONLY=K [M3_PRINT_TOYS=1] [M3_PRINT_SPECIAL_CAM=1] M3_PACK_OUT=X build/cab603_headless --make-scenery 4 --out D   # SB special K's own Scud run alone (0 bus 1 cat 2 tank 3 rocket; nothing written): its parts, Scud's camera in its axes every 100 frames
M3_SPECIAL_ONLY=2|3 M3_PRINT_SPECIAL_NEW=1 build/cab603_headless --make-scenery 4   # the tank's / rocket's run: START at 3700 (SPECIAL_ACT), the objects within 30 of the car each frame 3700-3760 (the shell 0x4bf9e, the flame 0x31f6c-0x31fb2)
M3_PRINT_SPECIAL_MEM=1 build/cab603_headless --make-scenery 4         # the special runs' memories against the race run's (where they differ) and their parts
M3_PRINT_PLAYER_TOY=1 ... --scud-course 4 ...                      # the player's toy in view space each picture (with the board's frame), the camera shift, Scud's camera for it (after GOAL!: the orbit pushed out, TECHNICAL 15 "The goal's orbit round a special car")
M3_PRINT_TOY_NEAR=1 / M3_PRINT_TOY_WORDS=1 / M3_PRINT_NODE_WORDS=30000 ...   # cars' nodes (display list, depth 2: RaceExtras::at_car_node) within 4 of the player's car (with each one's forward axis z) / each toy part's node words / a node's words (+ the list its child points into)
M3_PRINT_TOY_YAW=1 / M3_PRINT_TOY_BODY=1 build/cab603_headless --scud-course 4 --drive 3000 ...   # each toy's yaw and place where drawn (jumps: a toy on the wrong node) / each rigid node at a toy's car: taken as its body or not (aside, up, Daytona's crash clip lift; TECHNICAL 15 "The toys turning and jumping")
M3_BLUE_MODEL=72e359 ... --from-3d F.pic --gpu ...                 # that VROM model's untextured polygons blue (which model is a frame; M3_PRINT_MODELS lists them)
M3_PRINT_FRUSTUM=1 / M3_PRINT_LINES=1 ...                         # each viewport's tangents (l != r: off-centre, TECHNICAL 5) / each layer's line-scroll words ("(off)": bit 15 clear)
M3_PRINT_TRACK=1 M3_DRIVE_EVERY=50 build/cab603_headless --scud-course 4 --drive 3000 --gpu 248x192 ...   # SB's cat / rat track: its loop, where they are every 50 frames (with the player's place)
M3_PACK_IN=F M3_OBJ_HIDE=42a50-42ad0 ... --scenery N --from-3d F.pic  # another pack file; objects of those nodes not drawn
M3_STEER_EVERY=500 build/cab603_headless --make-scenery N             # the pack run's steering (position, speed, AI point); packs need the whole course covered
build/cab603_headless --mame-tint ... --from-3d F.pic                # textures tinted by MAME's rule (contour or word 3 bit 7); default Supermodel's: every textured polygon
M3_PE_LIGHT=1 ... --scenery N --from-3d F.pic                     # a Scud pack drawn with PE's lighting (compare)
M3_PRINT_VPL=1 build/cab603_headless --make-scenery N 2> vpl.txt     # every viewport's light + spotlight words each frame, `frame N` lines between (TECHNICAL 5d)
M3_PRINT_BAKE=1|2|3 [M3_BAKE_SKY=16] build/cab603_headless --make-scenery N   # the light bake: summary (probes; scenery per vertex: polygons, rays, time, tenths) / probes every 500 / what covers them
M3_PRINT_PROBE=1 [--no-baked-light] ... --scenery N --from-3d F.pic   # each car node's light along the track (misses: the nearest probe)
[--no-flame-light] [M3_FLAME_R=40 M3_FLAME_I=2.5 M3_FLAME_MAX=8 M3_FLAME_AHEAD=30] ... --scenery 1   # flame light (Settings; MEDIUM's torches as point lights, a per-polygon light mask); M3_PRINT_FLAMES=1 lists them / each viewport's
M3_PRINT_SHADOW=1 build/cab603_headless ... --live-shadows 1 --drive 2900   # the AI cars' shadow nodes met, and how deep
M3_PLAYER_CAR=x,y,z ... --from-3d F.pic                           # the player's car place for a .pic (it lacks car 0's: no shadow otherwise); take a `body dl` place
--bloom [M3_BLOOM_STRENGTH=1 M3_BLOOM_SELF=0.75 M3_BLOOM_LIT=0.05] ... --from-3d F.pic   # bloom (off by default since 2026-12-24; TECHNICAL 5d "Bloom"): strength, self-lit luma threshold, lit light beyond white
M3_NO_SPOT=1 ... --from-3d F.pic                                  # the Real3D spotlight not drawn (compare; sparks' light)
M3_VP_LIGHT_FROM=80032c ... --from-3d F.pic                        # every viewport lit as that one (the graft's one-light, on Scud's own frame)
M3_SM_LIGHT=0|2 --data data/scudplus ... --from-3d F.pic           # light past white: 0 off everywhere, 2 every Step 1.5+ memory (default: Scud, packs, and Daytona with Full sunlight)
--no-window-glare ...                                              # rivals' windows plain, a clearer windscreen from inside
--no-full-sun ... / M3_MICROTEXTURE=0 ...                          # Daytona's light held at 1 / no grain on near roads (core TECHNICAL 5x); both: the pictures before 2026-12-28
M3_MIPS=0 ... --from-3d F.pic                                      # textures' full size only, not the game's smaller copies (core TECHNICAL 5y): the pictures before 2027-01-02
M3_PACK_DUMP=1 M3_PACK_DUMP_AT=5484,5780 ... --make-scenery N --out D   # pack run: a list of frames (never an empty list: it dumps every frame)
M3_PACK_LAST=13000 M3_STEER_EVERY=125 M3_PACK_OUT=out/x.bin build/cab603_headless --make-scenery N --out D   # pack run to frame N (gas held on; cache untouched with PACK_OUT)
Supermodel pictures: Xwayland :7 + DISPLAY=:7 ref/supermodel/supermodel ...; magick import -display :7 -window root x.png (TECHNICAL 5d)
M3_PRINT_REC_LIGHT=1 build/cab603_headless --make-scenery N          # pack run: each viewport's sections and world sun a frame, animated ones marked (M3_PRINT_DOME: the light drawn)
M3_PRINT_OBJ_RANGE=34c00-34e00 build/cab603_headless --make-scenery N   # pack run: per frame, objects of that node range reached / kept, sample, camera (M3_PRINT_DOME: nearest sample, playhead)
M3_DMA_LOG=1 ... 2> dma.txt                                       # every Real3D DMA, its source
ffmpeg -pattern_type glob -i 'DIR/f*.png' -vf "scale=248:192,tile=6x5" -frames:v 1 sheet.png
```
