#pragma once

#include <array>
#include <vector>

#include "Utils/Vector2.h"
#include "Rect.h"
#include "Settings.h"

#define CONFIG_TILE_DIM 0.0625f
#define CONFIG_CHUNK_SIZE 64
#define CONFIG_CHUNKS_IN_MAP_COUNT 3
#define CONFIG_WORLD_CHUNK_COUNT 3

inline constexpr float TILE_DIM = CONFIG_TILE_DIM;
inline constexpr uint32_t CHUNK_SIZE = CONFIG_CHUNK_SIZE;
inline constexpr uint32_t CHUNKS_IN_MAP_COUNT = CONFIG_CHUNKS_IN_MAP_COUNT;
inline constexpr uint32_t CHUNKS_CELL_COUNT = CHUNK_SIZE * CHUNK_SIZE;
inline constexpr uint32_t WORLD_CHUNK_COUNT = CONFIG_WORLD_CHUNK_COUNT;
inline constexpr float CHUNK_DIM = CHUNK_SIZE * TILE_DIM;
inline constexpr float WORLD_DIM = CHUNK_DIM * WORLD_CHUNK_COUNT;
inline constexpr uint32_t WORLD_SIZE = CHUNKS_IN_MAP_COUNT * CHUNK_SIZE;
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
    Up,
    Right,
    Down,
    Left,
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
    std::array<ChunkInfo, CHUNKS_IN_MAP_COUNT * CHUNKS_IN_MAP_COUNT> chunks_info;

    std::vector<ChunkId> changed_chunk_ids; //! holds ids of chunks that have changes
                                            //
    utils::Vector2u map_size;

    void updateOnGpu()
    {
        changed_chunk_ids.clear();
        for (ChunkId i = 0; i < chunks.size(); ++i)
        {
            changed_chunk_ids.push_back(i);
        }
    }

    bool contains(Vec2 pos) const
    {
        return pos.x > 0.f && pos.x < map_size.x * TILE_DIM && pos.y > 0.f && pos.y < map_size.y * TILE_DIM;
    }
    bool contains(TileCoord coord) const
    {
        return coord.x >= 0 && coord.x < map_size.x && coord.y >= 0 && coord.y < map_size.y;
    }

    const uint32_t tileId(TileCoord coord) const
    {
        uint32_t chunk_x = coord.x / CHUNK_SIZE;
        uint32_t chunk_y = coord.y / CHUNK_SIZE;
        uint32_t local_x = coord.x % CHUNK_SIZE;
        uint32_t local_y = coord.y % CHUNK_SIZE;
        ChunkId chunk_id = chunk_x + chunk_y * CHUNKS_IN_MAP_COUNT;

        return chunk_id * CHUNKS_CELL_COUNT + (local_x + local_y * CHUNK_SIZE);
    }

    const Tile &operator[](TileCoord coord) const
    {
        assert(coord.x >= 0 && coord.x < WORLD_SIZE);
        assert(coord.y >= 0 && coord.y < WORLD_SIZE);

        uint32_t chunk_x = coord.x / CHUNK_SIZE;
        uint32_t chunk_y = coord.y / CHUNK_SIZE;
        uint32_t local_x = coord.x % CHUNK_SIZE;
        uint32_t local_y = coord.y % CHUNK_SIZE;
        ChunkId chunk_id = chunk_x + chunk_y * CHUNKS_IN_MAP_COUNT;

        return chunks[chunk_id].tiles[local_x + local_y * CHUNK_SIZE];
    }

    Tile &operator[](TileCoord coord)
    {
        assert(coord.x >= 0 && coord.x < WORLD_SIZE);
        assert(coord.y >= 0 && coord.y < WORLD_SIZE);

        uint32_t chunk_x = coord.x / CHUNK_SIZE;
        uint32_t chunk_y = coord.y / CHUNK_SIZE;
        uint32_t local_x = coord.x % CHUNK_SIZE;
        uint32_t local_y = coord.y % CHUNK_SIZE;
        ChunkId chunk_id = chunk_x + chunk_y * CHUNKS_IN_MAP_COUNT;

        return chunks[chunk_id].tiles[local_x + local_y * CHUNK_SIZE];
    }

    TileCoord tileCoord(uint32_t global_id) const
    {
        assert(global_id < WORLD_SIZE * WORLD_SIZE);

        uint32_t chunk_id = global_id / CHUNKS_CELL_COUNT;
        uint32_t local_id = global_id % CHUNKS_CELL_COUNT;
        uint32_t local_x = local_id % CHUNK_SIZE;
        uint32_t local_y = local_id / CHUNK_SIZE;
        uint32_t chunk_x = chunk_id % CHUNKS_IN_MAP_COUNT;
        uint32_t chunk_y = chunk_id / CHUNKS_IN_MAP_COUNT;
        return {chunk_x * CHUNK_SIZE + local_x, chunk_y * CHUNK_SIZE + local_y};
    }

    ChunkCoord chunkCoord(uint32_t chunk_id) const
    {
        return {chunk_id % CHUNKS_IN_MAP_COUNT, chunk_id / CHUNKS_IN_MAP_COUNT};
    }

    Tile &tileAt(TileCoord coord)
    {
        assert(coord.x >= 0 && coord.x < WORLD_SIZE);
        assert(coord.y >= 0 && coord.y < WORLD_SIZE);

        uint32_t chunk_x = coord.x / CHUNK_SIZE;
        uint32_t chunk_y = coord.y / CHUNK_SIZE;
        uint32_t local_x = coord.x % CHUNK_SIZE;
        uint32_t local_y = coord.y % CHUNK_SIZE;
        ChunkId chunk_id = chunk_x + chunk_y * CHUNKS_IN_MAP_COUNT;

        MapChunk &chunk = chunks.at(chunk_id);
        return chunk.tiles.at(local_x + local_y * CHUNK_SIZE);
    }

    const Tile &tileAt(TileCoord coord) const
    {
        assert(coord.x >= 0 && coord.x < WORLD_SIZE);
        assert(coord.y >= 0 && coord.y < WORLD_SIZE);

        uint32_t chunk_x = coord.x / CHUNK_SIZE;
        uint32_t chunk_y = coord.y / CHUNK_SIZE;
        uint32_t local_x = coord.x % CHUNK_SIZE;
        uint32_t local_y = coord.y % CHUNK_SIZE;
        ChunkId chunk_id = chunk_x + chunk_y * CHUNKS_IN_MAP_COUNT;

        const MapChunk &chunk = chunks.at(chunk_id);
        return chunk.tiles.at(local_x + local_y * CHUNK_SIZE);
    }

    void setTileAt(TileCoord coord, TileType type, TileDir dir)
    {
        ChunkId chunk_id = chunkIdAt(coord);
        tileAt(coord).type = type;
        tileAt(coord).dir = dir;
        changed_chunk_ids.push_back(chunk_id);
    }
    void setTileAt(TileCoord coord, TileType type)
    {
        ChunkId chunk_id = chunkIdAt(coord);
        tileAt(coord).type = type;
        changed_chunk_ids.push_back(chunk_id);
    }

    ChunkId chunkIdAt(TileCoord coord) const
    {
        int x = coord.x / CHUNK_SIZE;
        int y = coord.y / CHUNK_SIZE;
        return x + y * CHUNKS_IN_MAP_COUNT;
    }

    bool isInside(const TileCoord &coord) const
    {
        return coord.x > 0 &&
               coord.y > 0 &&
               coord.x < CHUNK_SIZE * CHUNKS_IN_MAP_COUNT - 1 &&
               coord.y < CHUNK_SIZE * CHUNKS_IN_MAP_COUNT - 1;
    }
};

constexpr TileCoord tileCoordAt(const utils::Vector2f &pos)
{
    return TileCoord{(int)std::floor((pos.x) / TILE_DIM),
                     (int)std::floor((pos.y) / TILE_DIM)};
}
constexpr ChunkCoord chunkCoordAt(const utils::Vector2f &pos)
{
    return ChunkCoord{(int)std::floor((pos.x) / CHUNK_DIM),
                      (int)std::floor((pos.y) / CHUNK_DIM)};
}

extern Map g_map;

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
    int ix = coord.x;
    int iy = coord.y;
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
    TileCoord tile_coord = tileCoordAt(pos);
    return g_map.tileAt(tile_coord);
}

inline Tile &getTileAt(TileCoord coord)
{
    return g_map.tileAt(coord);
}

inline Tile tileAt(utils::Vector2f pos)
{
    TileCoord tile_coord = tileCoordAt(pos);
    if (!g_map.isInside(tile_coord))
    {
        return Tile{.type = TileType::None};
    }
    return g_map.tileAt(tile_coord);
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
    return utils::Vector2f{coord} * TILE_DIM;
}
inline utils::Vector2f centerPos(TileCoord coord)
{
    return utils::Vector2f{coord} * TILE_DIM + utils::Vector2f{TILE_DIM / 2.f};
}

template <class Fn>
void forEachInRect(Map &map, TileCoord lower_left, TileCoord rect_size, Fn callback)
{
    for (uint32_t diy = 0; diy < rect_size.y; ++diy)
    {
        for (uint32_t dix = 0; dix < rect_size.x; ++dix)
        {
            callback(map, lower_left + TileCoord{dix, diy});
        }
    }
}

template <class Fn>
bool allOfInRect(const Map &map, TileCoord lower_left, TileCoord rect_size, Fn callback)
{
    for (uint32_t diy = 0; diy < rect_size.y; ++diy)
    {
        for (uint32_t dix = 0; dix < rect_size.x; ++dix)
        {
            TileCoord coord = lower_left + TileCoord{dix, diy};
            if (!callback(map, coord))
            {
                return false;
            }
        }
    }
    return true;
}
template <class Fn>
bool oneOfInRect(const Map &map, TileCoord lower_left, TileCoord rect_size, Fn callback)
{
    for (uint32_t diy = 0; diy < rect_size.y; ++diy)
    {
        for (uint32_t dix = 0; dix < rect_size.x; ++dix)
        {
            TileCoord coord = lower_left + TileCoord{dix, diy};
            if (callback(map, coord))
            {
                return true;
            }
        }
    }
    return false;
}
template <class Fn>
TileCoord findInRect(const Map &map, TileCoord lower_left, TileCoord rect_size, Fn callback)
{
    for (uint32_t diy = 0; diy < rect_size.y; ++diy)
    {
        for (uint32_t dix = 0; dix < rect_size.x; ++dix)
        {
            TileCoord coord = lower_left + TileCoord{dix, diy};
            if (callback(map, coord))
            {
                return coord;
            }
        }
    }
    return {WORLD_SIZE, WORLD_SIZE};
}


void saveMap(const Map &map, std::string map_filename);
void loadMap(Map &map, std::string map_filename);
