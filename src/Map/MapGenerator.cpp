#include "MapGenerator.h"

#include "Utils/RandomTools.h"
#include "Simplex.h"

struct osn_context *ctx = nullptr;

MapChunk generateCave(ChunkCoord coord, float cave_size)
{

    open_simplex_noise(utils::randi(10000), &ctx);

    MapChunk chunk;
    chunk.coords = coord;
    for (int xi = 0; xi < CHUNK_SIZE; ++xi)
    {
        for (int yi = 0; yi < CHUNK_SIZE; ++yi)
        {
            float value = open_simplex_noise2(ctx, (double)xi * TILE_SIZE / (cave_size), (double)yi * TILE_SIZE / (cave_size));
            if (value > 0.15)
            {
                chunk.tiles.at(yi * CHUNK_SIZE + xi).type = TileType::Rock;
            }
        }
    }
    return chunk;
}

void generateWorld()
{

    constexpr int CHUNK_COUNT = 20; 
    constexpr int CENTER_CHUNK = chunkCoordAt(WORLD_CENTER).x;
    
    for (int ix = -CHUNK_COUNT; ix <= CHUNK_COUNT / 2; ++ix)
    {
        for (int iy = -CHUNK_COUNT / 2; iy <= CHUNK_COUNT / 2; ++iy)
        {
            MapChunk chunk;
            if (utils::randi(10) <= 5)
            {
                chunk = generateCave({ix + CENTER_CHUNK, iy + CENTER_CHUNK}, 100);
            }
            chunk.coords = {CENTER_CHUNK + ix, CENTER_CHUNK + iy};
            
            saveChunk(chunk);
        }
    }
}