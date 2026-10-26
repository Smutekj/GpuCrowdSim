#pragma once

#include <deque>

#include "Utils/Vector2.h"

#include "Chunk.h"

struct RayCastResultTile
{
    utils::Vector2f pos;
    float distance;
    TileType tile = TileType::None;
    TileCoord coord;
};
struct RayCastResultDirect
{
    utils::Vector2f hit_point;
    float distance = std::numeric_limits<float>::infinity();
    TileType tile = TileType::None;
    bool reached_target = false; 
};

void resetPathfinding();
std::deque<utils::Vector2f> findNewPath(utils::Vector2f start_pos, utils::Vector2f end_pos);
std::deque<utils::Vector2f> resetAndFindNewPath(utils::Vector2f start_pos, utils::Vector2f end_pos);

RayCastResultTile rayCastMap(const Map &map, utils::Vector2f start, utils::Vector2f dir, float max_distance);
RayCastResultDirect rayCastDirect(const Map &map, utils::Vector2f start, utils::Vector2f target);
RayCastResultDirect lineOfSight(Vec2 start, Vec2 end);


class Renderer;
class Assets;
void drawPathfinder(Vec2 target_pos, Renderer& canvas, Assets& assets);
