#pragma once

#include <functional>

#include "Chunk.h"


void collideWithMap(Map &map,
                    utils::Vector2f &pos,
                    utils::Vector2f &vel,
                    utils::Vector2f size,
                    std::function<void(TileCoord, Tile &)> on_collision = [](auto, auto&){});