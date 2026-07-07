#pragma once

#include <array>

#include "Utils/Vector2.h"
#include "Rect.h"

#define TILE_SIZE 20
#define CHUNK_SIZE 32
#define CHUNKS_IN_MAP_COUNT 7

inline constexpr float CHUNK_DIM = CHUNK_SIZE * TILE_SIZE;
using ChunkCoord = utils::Vector2i;

enum class TileDir
{

};

enum class TileType
{
    None = 0,
    Rock,
    Uranium,
    Plutonium,
    Gold,
    Count,
};

struct Tile
{
    static constexpr float SIZE = 20;
    TileType type = TileType::None;
};

enum class ChunkState
{
    Loaded,
    Unloaded,
    Loading,
    Saving,
};

using ChunkId = int;
struct MapChunk
{
    std::array<Tile, CHUNK_SIZE * CHUNK_SIZE> tiles;

    ChunkCoord coords;

    ChunkState state = ChunkState::Unloaded;

    ChunkId left;
    ChunkId right;
    ChunkId top;
    ChunkId bot;

    utils::Vector2f center() const
    {
        return {(coords.x + 0.5f) * CHUNK_DIM,
                (coords.y + 0.5f) * CHUNK_DIM};
    }
    utils::Vector2f lowerLeft() const
    {
        return {(coords.x) * CHUNK_DIM,
                (coords.y) * CHUNK_DIM};
    }

    bool isIn(const utils::Vector2f &query) const
    {
        utils::Vector2f ll = lowerLeft();
        return query.x >= ll.x && query.x <= ll.x + CHUNK_DIM &&
               query.y >= ll.y && query.y <= ll.y + CHUNK_DIM;
    }
    bool intersetcts(const Rectf &query) const
    {
        utils::Vector2f ll = lowerLeft();
        Rectf chunk_bounds = {ll.x, ll.y, CHUNK_DIM, CHUNK_DIM};
        return chunk_bounds.intersects(query);
    }
};

struct Map
{
    std::array<MapChunk, CHUNKS_IN_MAP_COUNT * CHUNKS_IN_MAP_COUNT> chunks;
    ChunkCoord lower_left_coord;
};
extern Map g_map;

inline ChunkCoord chunkCoordAt(const utils::Vector2f &pos)
{
    return ChunkCoord{(int)std::floor(pos.x / CHUNK_DIM),
                      (int)std::floor(pos.y / CHUNK_DIM)};
}

inline MapChunk *chunkAt(const utils::Vector2f &pos)
{
    ChunkCoord chunk_coord = chunkCoordAt(pos);

    // int xi = (int)std::floor((pos.x - chunk_coord.x * CHUNK_DIM) / TILE_SIZE);
    // int yi = (int)std::floor((pos.y - chunk_coord.y * CHUNK_DIM) / TILE_SIZE);

    for (MapChunk &chunk : g_map.chunks)
    {
        if (chunk.coords == chunk_coord)
        {
            return &chunk;
        }
    }
    return nullptr;
}

inline MapChunk *getChunk(ChunkCoord coord)
{
    int ix = coord.x - g_map.lower_left_coord.x;
    int iy = coord.y - g_map.lower_left_coord.y;
    int id = ix + iy * CHUNKS_IN_MAP_COUNT;
    if (id < 0 || id >= g_map.chunks.size())
    {
        return nullptr;
    }
    return &g_map.chunks.at(id);
}

inline Tile tileAt(const utils::Vector2f pos)
{
    MapChunk *p_chunk = chunkAt(pos);
    if (!p_chunk)
    {
        return Tile{.type = TileType::None};
    }
    utils::Vector2f ll = p_chunk->lowerLeft();
    int ix = std::floor((pos.x - ll.x) / TILE_SIZE);
    int iy = std::floor((pos.y - ll.y) / TILE_SIZE);
    int tile_ind = iy * CHUNK_SIZE + ix;
    assert(tile_ind >= 0 && tile_ind < CHUNK_SIZE * CHUNK_SIZE);
    return p_chunk->tiles.at(tile_ind);
}

bool loadChunk(ChunkCoord chunk_coord, MapChunk &chunk);
void loadChunksAroundPlayer(utils::Vector2f player_pos, utils::Vector2f distance);
void saveChunk(const MapChunk &chunk);
