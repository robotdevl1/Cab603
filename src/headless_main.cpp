// cab603_headless: Cab603's games on the core's headless tool (app::headless,
// src/core/tools/headless.cpp; core split step 6c, TECHNICAL 18): the board
// with no window, for tests and studies. Our code (MIT).
#include "core/app/headless.h"
#include "games/cab_module.h"

int main(int argc, char** argv) {
    // never freed, as the window's (the game's threads may outlive the run)
    cab::Module& game = *new cab::Module;
    return app::headless(game, argc, argv);
}
