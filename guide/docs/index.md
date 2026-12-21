# Cab603, the guide

Cab603 is a native PC port of the 1998 arcade game Daytona USA 2: Power
Edition, built on our own emulation of its board, Sega's Model 3 Step 2.1.
This guide shows how such a port is built and how it works, one part at a
time, each part building on the ones before.

It is written for someone who knows C++ but has not written an emulator.
The project's lab notebook, `TECHNICAL.md` in the repository, stays the
record of every finding; the guide teaches from it and names its sections
for the detail. The core's findings (the board, the picture, the sound,
the poll-loop skip, the recompiler, the import, the Windows build and
Android: sections 2, 5, 6, 7, 8, 16 and 17) live in the core's own
repository since the core became
[core603](https://github.com/robotdevl1/core603), in its
`docs/TECHNICAL.md`, under the same numbers and headings: a "TECHNICAL 8"
in a chapter is read there.

## How each chapter goes

1. What you will learn, and what it builds on.
2. How the hardware behaves, in plain words, with a diagram.
3. How we found it out: the tool and the command.
4. How our code does it: the files, small excerpts of our own code.
5. Try it: commands to run and what you should see.
6. What went wrong: real bugs as short case studies.

## The parts

| Part | What it covers |
|---|---|
| 0. Start | What Cab603 is, the clean-room and shareable-binary rules, a glossary |
| 1. Use it | Building, importing the ROMs, the window, the headless tool |
| 2. The board | Model 3 Step 2.1: its chips, memory map, boot; MAME as the reference |
| 3. The CPU | The PowerPC 603 interpreter and the poll-loop skip |
| 4. The recompiler | The game's code translated on the player's machine |
| 5. The picture | Tiles, the Real3D scene, the Vulkan renderer, the modern look |
| 6. The sound | The sound board |
| 7. Controls | Inputs, wheels, force feedback |
| 8. The front end | Menus, the arcade look, the operator's settings |
| 9. Widescreen | 4:3 to 32:9 and the HUD spread |
| 10. The dome | Battle on the Edge's scenery in Power Edition |
| 11. Linked play | The comm board over the network |
| 12. Scud Race Plus | The second game, and its courses in Daytona |
| 13. Import and sharing | The player's zips, and what may ship |
| 14. Android | The port to phones |
| 15. Testing and releases | Tests, CI, releases, debugging tools |

!!! warning "What this guide never holds"
    No part of any game: no ROM bytes, no disassembly, no screenshots.
    Pictures of the game are linked from the repository's `media` branch,
    as the README does.
