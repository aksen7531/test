#include "game.h"
#include "terminal.h"

int main() {
    term::init();
    Game game;
    game.run();
    term::shutdown();
    return 0;
}
