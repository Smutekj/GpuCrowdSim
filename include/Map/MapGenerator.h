#pragma once

#include <functional>

#include "Chunk.h"

void generateMap(utils::Vector2u map_size);
void generateWorld();
void smoothWorld();

namespace world_gen
{

    struct WorldGenerationProperties
    {
        float cave_size = 0.4f;
        float threshold = 0.1f;
    };

    extern WorldGenerationProperties g_world_gen_properties;
    
    void removeInside(TileCoord coord, uint32_t thickness);

} // world_gen