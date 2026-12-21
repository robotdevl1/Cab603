// cab603: Daytona USA 2 and Scud Race Plus in a window, on the core's shell
// (app::run, src/core/app/run.cpp) with Cab603's games (cab::Module,
// src/games/cab_module.h; core split step 6b, TECHNICAL 18). Our code (MIT).
#include "core/app/game_module.h"
#include "games/cab_module.h"
#include <SDL3/SDL_main.h>   // Windows: WinMain calls our main; Android: SDL's activity calls it

int main(int argc, char** argv) {
    // never freed: the game's threads (the dome's loader, the Preparer's
    // makers) may outlive run, as the board's
    cab::Module& game = *new cab::Module;
    return app::run(game, argc, argv);
}
