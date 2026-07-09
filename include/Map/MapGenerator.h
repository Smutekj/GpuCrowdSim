#pragma once

#include "Chunk.h"

MapChunk generateCave(ChunkCoord coord, float cave_size);
void generateWorld();

struct RayCastResultTile
{
    utils::Vector2f pos;
    float distance;
    TileType tile = TileType::None;
    TileCoord coord;
};
void collideWithMap(const Map &map, utils::Vector2f &pos, utils::Vector2f &vel, utils::Vector2f size);
RayCastResultTile rayCastMap(const Map &map, utils::Vector2f start, utils::Vector2f dir, float max_distance);
