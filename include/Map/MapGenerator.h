#pragma once

#include <functional>

#include "Chunk.h"

void generateWorld();
void smoothWorld();

void collideWithMap(Map &map,
                    utils::Vector2f &pos,
                    utils::Vector2f &vel,
                    utils::Vector2f size,
                    std::function<void(Tile &)> on_collision = [](Tile& tile){});
