#pragma once

#include <array>
#include <vector>

#include "Utils/Vector2.h"
#include "Rect.h"
#include "Settings.h"

#define CONFIG_TILE_DIM 0.0625f
#define CONFIG_CHUNK_SIZE 64
#define CONFIG_CHUNKS_IN_MAP_COUNT 16
#define CONFIG_WORLD_CHUNK_COUNT 100

inline constexpr float TILE_DIM = CONFIG_TILE_DIM;
inline constexpr uint32_t CHUNK_SIZE = CONFIG_CHUNK_SIZE;
inline constexpr uint32_t CHUNKS_IN_MAP_COUNT = CONFIG_CHUNKS_IN_MAP_COUNT;
inline constexpr uint32_t WORLD_CHUNK_COUNT = CONFIG_WORLD_CHUNK_COUNT;
inline constexpr float CHUNK_DIM = CHUNK_SIZE * TILE_DIM;
inline constexpr float WORLD_DIM = CHUNK_DIM * WORLD_CHUNK_COUNT;
inline constexpr utils::Vector2f WORLD_CENTER = {WORLD_DIM / 2.f, WORLD_DIM / 2.f};

using ChunkCoord = utils::Vector2u;
using TileCoord = utils::Vector2u;

enum class TileDir : int
{
    Center = 0,
    UpRight,
    DownRight,
    DownLeft,
    UpLeft,
    Count
};

DESCRIBED_ENUM(TileType, int,
               None,
               Rock,
               Uranium,
               Platinum,
               Gold,
               Building,
               Count)

struct Tile
{
    static constexpr float SIZE = 20;
    TileType type = TileType::None;
    TileDir dir = TileDir::Center;
};

enum class ChunkState
{
    Loaded,
    Unloaded,
    Loading,
    Saving,
};

using ChunkId = uint32_t;
static inline constexpr ChunkId NULL_CHUNK_ID = std::numeric_limits<ChunkId>::max();
struct MapChunk
{
    std::array<Tile, CHUNK_SIZE * CHUNK_SIZE> tiles;
};

struct ChunkInfo
{

    ChunkCoord coords;
    ChunkId id;

    ChunkState state = ChunkState::Unloaded;

    ChunkId left;
    ChunkId right;
    ChunkId top;
    ChunkId bot;
    utils::Vector2f center() const
    {
        return {(coords.x + 0.5f) * CHUNK_DIM - WORLD_CENTER.x,
                (coords.y + 0.5f) * CHUNK_DIM - WORLD_CENTER.y};
    }
    utils::Vector2f lowerLeft() const
    {
        return {(coords.x) * CHUNK_DIM - WORLD_CENTER.x,
                (coords.y) * CHUNK_DIM - WORLD_CENTER.y};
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
    std::array<ChunkInfo, CHUNKS_IN_MAP_COUNT * CHUNKS_IN_MAP_COUNT> chunks_info;
    ChunkCoord lower_left_coord;

    std::vector<ChunkId> changed_chunk_ids; //! holds ids of chunks that have changes

    Tile &tileAt(TileCoord coord)
    {
        ChunkId chunk_id = chunkIdAt(coord);
        MapChunk &chunk = chunks.at(chunk_id);
        ChunkInfo info = chunks_info[chunk_id];
        int x = coord.x - info.coords.x * CHUNK_SIZE;
        int y = coord.y - info.coords.y * CHUNK_SIZE;
        return chunk.tiles.at(x + y * CHUNK_SIZE);
    }

    void setTileAt(TileCoord coord, TileType type)
    {
        ChunkId chunk_id = chunkIdAt(coord);

        MapChunk &chunk = chunks.at(chunk_id);
        ChunkInfo info = chunks_info[chunk_id];
        int x = coord.x - info.coords.x * CHUNK_SIZE;
        int y = coord.y - info.coords.y * CHUNK_SIZE;
        chunk.tiles.at(x + y * CHUNK_SIZE).type = type;

        changed_chunk_ids.push_back(chunk_id);
    }

    ChunkId chunkIdAt(TileCoord coord)
    {
        int x = coord.x / CHUNK_SIZE - lower_left_coord.x;
        int y = coord.y / CHUNK_SIZE - lower_left_coord.y;
        return x + y * CHUNKS_IN_MAP_COUNT;
    }
};
extern Map g_map;

constexpr TileCoord tileCoordAt(const utils::Vector2f &pos)
{
    return TileCoord{(int)std::floor((pos.x + WORLD_CENTER.x) / TILE_DIM),
                     (int)std::floor((pos.y + WORLD_CENTER.y) / TILE_DIM)};
}
constexpr ChunkCoord chunkCoordAt(const utils::Vector2f &pos)
{
    return ChunkCoord{(int)std::floor((pos.x + WORLD_CENTER.x) / CHUNK_DIM),
                      (int)std::floor((pos.y + WORLD_CENTER.y) / CHUNK_DIM)};
}

inline MapChunk &chunkAt(utils::Vector2f pos)
{
    return g_map.chunks.at(g_map.chunkIdAt(pos));
}

inline MapChunk *findChunkAt(utils::Vector2f pos)
{
    ChunkCoord chunk_coord = chunkCoordAt(pos);

    for (std::size_t chunk_id = 0; chunk_id < g_map.chunks.size(); ++chunk_id)
    {
        if (g_map.chunks_info.at(chunk_id).coords == chunk_coord)
        {
            return g_map.chunks.data() + chunk_id;
        }
    }
    return nullptr;
}

inline ChunkId getChunk(ChunkCoord coord)
{
    int ix = coord.x - g_map.lower_left_coord.x;
    int iy = coord.y - g_map.lower_left_coord.y;
    int id = ix + iy * CHUNKS_IN_MAP_COUNT;
    if (id < 0 || id >= g_map.chunks.size())
    {
        return NULL_CHUNK_ID;
    }
    return id;
}

inline ChunkCoord chunkFromTile(TileCoord coord)
{
    return ChunkCoord{
        coord.x / CHUNK_SIZE,
        coord.y / CHUNK_SIZE};
}

inline Tile &getTileAt(utils::Vector2f pos)
{

    ChunkId id = g_map.chunkIdAt(tileCoordAt(pos));
    assert(id >= CHUNKS_IN_MAP_COUNT * CHUNKS_IN_MAP_COUNT);

    ChunkInfo &chunk_info = g_map.chunks_info.at(id);
    utils::Vector2f ll = chunk_info.lowerLeft();
    int ix = std::floor((pos.x - ll.x) / TILE_DIM);
    int iy = std::floor((pos.y - ll.y) / TILE_DIM);
    int tile_ind = iy * CHUNK_SIZE + ix;
    assert(tile_ind >= 0 && tile_ind < CHUNK_SIZE * CHUNK_SIZE);
    return g_map.chunks.at(id).tiles.at(tile_ind);
}

inline Tile &getTileAt(TileCoord coord)
{
    return g_map.tileAt(coord);
}

inline Tile tileAt(utils::Vector2f pos)
{
    ChunkId id = g_map.chunkIdAt(tileCoordAt(pos));
    if (id >= CHUNKS_IN_MAP_COUNT * CHUNKS_IN_MAP_COUNT)
    {
        return Tile{.type = TileType::None};
    }

    ChunkInfo &chunk_info = g_map.chunks_info.at(id);
    utils::Vector2f ll = chunk_info.lowerLeft();
    int ix = std::floor(std::abs((pos.x - ll.x)) / TILE_DIM);
    int iy = std::floor(std::abs((pos.y - ll.y)) / TILE_DIM);
    int tile_ind = iy * CHUNK_SIZE + ix;
    assert(tile_ind >= 0 && tile_ind < CHUNK_SIZE * CHUNK_SIZE);
    if (tile_ind < 0 || tile_ind >= CHUNK_SIZE * CHUNK_SIZE)
    {
        return Tile{.type = TileType::None};
    }
    return g_map.chunks.at(id).tiles.at(tile_ind);
}

bool loadChunk(ChunkCoord chunk_coord, MapChunk &chunk);
void loadChunksAroundPlayer(utils::Vector2f player_pos, utils::Vector2f distance);
void saveChunk(const MapChunk &chunk, ChunkCoord coord);

inline utils::Vector2f snapToGrid(utils::Vector2f pos)
{
    return {
        std::floor(pos.x / TILE_DIM) * TILE_DIM,
        std::floor(pos.y / TILE_DIM) * TILE_DIM,
    };
}
enum class SnapMode
{
    Center,
    Corner,
};

inline utils::Vector2f snapToGrid(utils::Vector2f pos, SnapMode mode_x, SnapMode mode_y)
{
    return {
        (std::floor(pos.x / TILE_DIM) + 0.5 * (mode_x == SnapMode::Center)) * TILE_DIM,
        (std::floor(pos.y / TILE_DIM) + 0.5 * (mode_y == SnapMode::Center)) * TILE_DIM,
    };
}

inline utils::Vector2f cornerPos(TileCoord coord)
{
    return utils::Vector2f{coord} * TILE_DIM - WORLD_CENTER;
}
inline utils::Vector2f centerPos(TileCoord coord)
{
    return utils::Vector2f{coord} * TILE_DIM + utils::Vector2f{TILE_DIM / 2.f} - WORLD_CENTER;
}