---
name: mame-reference
description: Run MAME as the reference for dayto2pe or daytona2 (SINGLE NVRAM, snapshot runs with scripted inputs, traces) and compare with our board. Use when a picture, sound or behaviour must be checked against MAME.
---
# MAME as the reference (TECHNICAL 3)

MAME runs at a fraction of real speed: start runs **in the background**, and
look at a contact sheet, not at each snapshot. MAME does not repeat frame for
frame (the RTC is the host's time): script against the screen, and press start
repeatedly over a window rather than once. `set_value` holds until changed.

1. NVRAM with LINK ID SINGLE (a new EEPROM waits forever on THIS IS MASTER
   CONTROLLER). PE: made once by `tools/mame/link_single.lua` into
   `ref/mame-nv-single/`. BotE: its GAME ASSIGNMENTS screen differs, so use
   ours: `ref/nv-ours/daytona2-single.bin` copied to `<nvdir>/daytona2/eeprom`;
   Scud Plus likewise `ref/nv-ours/scudplus-single.bin` in
   `<nvdir>/scudplus/eeprom` (TECHNICAL 14: MAME's `scudplus` runs attract and
   races frame for frame with ours; inputs (dayto2pe too): `AN0:Paddle` the wheel
   (0x80 centre), `AN1:P1 Pedal 1` gas, `AN2:P1 Pedal 2` brake; ~5 min for 9000 frames).
2. A snapshot run from a copy of that NVRAM:
   ```
   cd ref && rm -rf mame-nv-run && cp -r mame-nv-single mame-nv-run && \
     SHOT_EVERY=300 [SHOT_FROM=F] PRESS="1300-1305:IN0:Coin 1,1400-1405:IN0:1 Player Start,2900-7000:AN1:P1 Pedal 1=255" \
     mame dayto2pe -rompath roms -video none -sound none -nothrottle -seconds_to_run 150 \
     -snapshot_directory mame-snap -snapname 'NAME/f%i' -cfg_directory mame-cfg \
     -nvram_directory mame-nv-run -autoboot_script ../core/tools/mame/shots.lua -noplugins > ../out/mame_NAME.log 2>&1
   ```
   TEST menu: `testmenu.lua` (MENU_PRESS / MENU_SHOTS timed from its opening).
   Physics against ours: `drive_replay.lua` (WHEEL=our `M3_DRIVE_LOG`, WHEEL_START=
   our frame the car word +4 = CAR_ID, GAS_FROM, LOG: the car each frame; TECHNICAL 15
   "The Hornet's handling is the game's own"; matched ours frame for frame).
   CPU trace: `trace.lua`. ROM regions: `region_samples.lua` + `core/tools/dev/check_regions.py`.
3. Snapshots are numbered by shot (f0000 = the first), not by frame.
   Compare: `ffmpeg -pattern_type glob -i 'ref/mame-snap/NAME/f*.png' -vf "scale=248:192,tile=6x5" -frames:v 1 sheet.png`
   beside ours at matching moments (by what is on screen).
4. MAME is not always right (NOT WORKING sets; its DSB2): write down what
   differs and why in TECHNICAL before copying anything.
