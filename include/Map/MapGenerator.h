#pragma once

#include <functional>
#include <vector>

#include <Vertex.h>

#include "Chunk.h"

Map generateNewMap(utils::Vector2u map_size);
void generateMap(utils::Vector2u map_size);
void smoothWorld();
Map smoothWorld(const Map& old_map);
Map smoothSolidWalls(const Map &input_map);
Map smoothSolidWalls2(const Map &old_map);
std::vector<TileCoord> extractEdgeTiles(const Map& map, TileCoord coord, uint32_t thickness = 0);
std::vector<TileCoord> extractAllEdgeTiles(const Map& map,  uint32_t thickness = 0);
std::vector<Vec2> extractBorder(const Map& map, TileCoord coord);
std::vector<std::vector<Vec2>> extractBorders(const Map& map, TileType type);
std::vector<std::vector<Vec2>> extractBorder2(const Map& map, TileCoord coord);
std::vector<Vec2> connectStraightSegments(const std::vector<Vec2> &path);
std::vector<Vertex> getPathMeshCircular(const std::vector<Vec2> &path, float width, float radius, Color c_in1, Color c_in2, Color c_out1, Color c_out2);
void elevateTilesInRect(Map &map, TileCoord lower_left, TileCoord size);
void makePlatform(Map &map, TileCoord coord, TileDir dir);

namespace world_gen
{

    struct WorldGenerationProperties
    {
        float cave_size = 0.4f;
        float threshold = 0.1f;
    };

    extern WorldGenerationProperties g_world_gen_properties;

    Map removeInside(const Map& map, TileCoord coord, uint32_t thickness);

} // world_gen