#include "pocketos/game.h"

void game_frame(PocketOSAppContext& app, pocketos::game::World& world,
                float delta_seconds) {
    world.update(delta_seconds);
    world.render(app);
}
