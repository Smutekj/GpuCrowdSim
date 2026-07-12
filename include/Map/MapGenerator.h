#pragma once

#include "Chunk.h"

std::pair<MapChunk, ChunkInfo> generateCave(ChunkCoord coord, float cave_size);
void generateWorld();
void smoothWorld();
void generateHexWorld(float cave_size);

struct RayCastResultTile
{
    utils::Vector2f pos;
    float distance;
    TileType tile = TileType::None;
    TileCoord coord;
};
void collideWithMap(const Map &map, utils::Vector2f &pos, utils::Vector2f &vel, utils::Vector2f size);
RayCastResultTile rayCastMap(const Map &map, utils::Vector2f start, utils::Vector2f dir, float max_distance);
