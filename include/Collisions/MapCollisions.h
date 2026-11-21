#pragma once

#include <functional>

#include "Chunk.h"


void collideWithMap(const Map &map,
                    utils::Vector2f &pos,
                    utils::Vector2f &vel,
                    utils::Vector2f size,
                    std::function<void(TileCoord, const Tile &)> on_collision = [](auto, auto&){});