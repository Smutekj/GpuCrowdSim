#pragma once

#include <array>
#include <vector>

#include "Utils/Vector2.h"
#include "Rect.h"
#include "Settings.h"
#include "../Resources/Shaders/map/commonBindings.h"

#define CONFIG_TILE_DIM 0.0625f
#define CONFIG_CHUNK_SIZE 16
#define CONFIG_CHUNKS_IN_MAP_COUNT 16
#define CONFIG_WORLD_CHUNK_COUNT 16

inline constexpr float TILE_DIM = CONFIG_TILE_DIM;
inline constexpr uint32_t CHUNK_SIZE = CONFIG_CHUNK_SIZE;
inline constexpr uint32_t CHUNKS_IN_MAP_COUNT = CONFIG_CHUNKS_IN_MAP_COUNT;
inline constexpr uint32_t CHUNKS_CELL_COUNT = CHUNK_SIZE * CHUNK_SIZE;
inline constexpr uint32_t WORLD_CHUNK_COUNT = CONFIG_WORLD_CHUNK_COUNT;
inline constexpr float CHUNK_DIM = CHUNK_SIZE * TILE_DIM;
inline constexpr float WORLD_DIM = CHUNK_DIM * WORLD_CHUNK_COUNT;
inline constexpr uint32_t WORLD_SIZE = CHUNKS_IN_MAP_COUNT * CHUNK_SIZE;

using ChunkCoord = utils::Vector2u;
using TileCoord = utils::Vector2u;

enum class TileDir : uint8_t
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

DESCRIBED_ENUM(TileType, uint8_t,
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
    uint8_t height = 0u;
    uint8_t navigable = 0u;
};

enum class Direction : uint8_t
{
    Right = 0,
    Down,
    Left,
    Up,
};

inline bool isNavigable(const Tile &tile)
{
    return (tile.navigable & (1u << TILE_IS_SOLID_BIT_OFFSET)) == 0u;
}
inline bool isSolid(const Tile &tile)
{
    return (tile.navigable & (1u << TILE_IS_SOLID_BIT_OFFSET)) != 0u;
}

inline void unsetEdge(Tile &tile, Direction dir)
{
    uint32_t dir_bit_offset = 2u + (uint32_t)dir;
    tile.navigable &= (~(1u << dir_bit_offset));
}
inline void setEdge(Tile &tile, Direction dir)
{
    uint32_t dir_bit_offset = 2u + (uint32_t)dir;
    tile.navigable |= (1u << dir_bit_offset);
}
inline bool isEdge(const Tile &tile, Direction dir)
{
    uint32_t dir_bit_offset = 2u + (uint32_t)dir;
    return (tile.navigable & (1u << dir_bit_offset)) != 0u;
}

inline void unsetPlatform(Tile &tile)
{
    tile.navigable &= (~(1u << 6u));
}
inline void setPlatform(Tile &tile)
{
    tile.navigable |= (1u << 6u);
}
inline bool isPlatform(const Tile &tile)
{
    return (tile.navigable & (1u << 6u)) != 0u;
}

enum class ChunkState
{
    Loaded,
    Unloaded,
    Loading,
    Saving,
};

using ChunkId = uint32_t;
static inline constexpr ChunkId NULL_CHUNK_ID = std::numeric_limits<ChunkId>::max();
template <class TileDataType>
struct MapChunkT
{
    std::array<TileDataType, CHUNK_SIZE * CHUNK_SIZE> tiles;
};
using MapChunk = MapChunkT<Tile>;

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

static constexpr std::array<Vec2i, 9> OFFSETS = {
    Vec2i{0, 0},
    Vec2i{1, 1},
    Vec2i{1, -1},
    Vec2i{-1, -1},
    Vec2i{-1, 1},
    Vec2i{0, 1},
    Vec2i{1, 0},
    Vec2i{0, -1},
    Vec2i{-1, 0},
};

template <class TileDataType>
struct MapT
{
    std::array<MapChunkT<TileDataType>, CHUNKS_IN_MAP_COUNT * CHUNKS_IN_MAP_COUNT> chunks;

    std::vector<ChunkId> changed_chunk_ids; //! holds ids of chunks that have changes

    utils::Vector2u map_size;

    void updateOnGpu()
    {
        changed_chunk_ids.clear();
        for (ChunkId i = 0; i < chunks.size(); ++i)
        {
            changed_chunk_ids.push_back(i);
        }
    }

    uint32_t tilesCount() const
    {
        return map_size.x * map_size.y;
    }

    utils::Vector2u chunksCount() const
    {
        assert(map_size.x % CHUNK_SIZE == 0);
        assert(map_size.y % CHUNK_SIZE == 0);
        return {map_size.x / CHUNK_SIZE, map_size.y / CHUNK_SIZE};
    }

    Vec2 dim() const
    {
        return Vec2{map_size} * TILE_DIM;
    }

    TileCoord centerTileCoord() const
    {
        return TileCoord{map_size.x / 2, map_size.y / 2};
    }

    Vec2 center() const
    {
        return Vec2{map_size} * TILE_DIM / 2.;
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

    const TileDataType &operator[](TileCoord coord) const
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

    TileDataType &operator[](TileCoord coord)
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

    Vec2 chunkLowerLeft(uint32_t chunk_id) const
    {
        return Vec2{chunkCoord(chunk_id)} * CHUNK_DIM;
    }

    const TileDataType &tileAt(TileCoord coord, TileDir dir) const
    {
        assert(coord.x >= 0 && coord.x < WORLD_SIZE);
        assert(coord.y >= 0 && coord.y < WORLD_SIZE);

        coord += OFFSETS[(uint32_t)dir];

        uint32_t chunk_x = coord.x / CHUNK_SIZE;
        uint32_t chunk_y = coord.y / CHUNK_SIZE;
        uint32_t local_x = coord.x % CHUNK_SIZE;
        uint32_t local_y = coord.y % CHUNK_SIZE;
        ChunkId chunk_id = chunk_x + chunk_y * CHUNKS_IN_MAP_COUNT;

        auto &chunk = chunks.at(chunk_id);
        return chunk.tiles.at(local_x + local_y * CHUNK_SIZE);
    }
    TileDataType &tileAt(TileCoord coord, TileDir dir)
    {
        assert(coord.x >= 0 && coord.x < WORLD_SIZE);
        assert(coord.y >= 0 && coord.y < WORLD_SIZE);

        coord += OFFSETS[(uint32_t)dir];

        uint32_t chunk_x = coord.x / CHUNK_SIZE;
        uint32_t chunk_y = coord.y / CHUNK_SIZE;
        uint32_t local_x = coord.x % CHUNK_SIZE;
        uint32_t local_y = coord.y % CHUNK_SIZE;
        ChunkId chunk_id = chunk_x + chunk_y * CHUNKS_IN_MAP_COUNT;

        auto &chunk = chunks.at(chunk_id);
        return chunk.tiles.at(local_x + local_y * CHUNK_SIZE);
    }

    TileDataType &tileAt(TileCoord coord)
    {
        assert(coord.x >= 0 && coord.x < WORLD_SIZE);
        assert(coord.y >= 0 && coord.y < WORLD_SIZE);

        uint32_t chunk_x = coord.x / CHUNK_SIZE;
        uint32_t chunk_y = coord.y / CHUNK_SIZE;
        uint32_t local_x = coord.x % CHUNK_SIZE;
        uint32_t local_y = coord.y % CHUNK_SIZE;
        ChunkId chunk_id = chunk_x + chunk_y * CHUNKS_IN_MAP_COUNT;

        auto &chunk = chunks.at(chunk_id);
        return chunk.tiles.at(local_x + local_y * CHUNK_SIZE);
    }

    const TileDataType &tileAt(TileCoord coord) const
    {
        assert(coord.x >= 0 && coord.x < WORLD_SIZE);
        assert(coord.y >= 0 && coord.y < WORLD_SIZE);

        uint32_t chunk_x = coord.x / CHUNK_SIZE;
        uint32_t chunk_y = coord.y / CHUNK_SIZE;
        uint32_t local_x = coord.x % CHUNK_SIZE;
        uint32_t local_y = coord.y % CHUNK_SIZE;
        ChunkId chunk_id = chunk_x + chunk_y * CHUNKS_IN_MAP_COUNT;

        const auto &chunk = chunks.at(chunk_id);
        return chunk.tiles.at(local_x + local_y * CHUNK_SIZE);
    }

    void setTileAt(TileCoord coord, TileDataType type)
    {
        ChunkId chunk_id = chunkIdAt(coord);
        tileAt(coord) = type;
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
               coord.x < map_size.x - 1 &&
               coord.y < map_size.y - 1;
    }
};

constexpr TileCoord tileCoordAt(const utils::Vector2f &pos)
{
    return TileCoord{(int)std::floor(std::max(pos.x, 0.f) / TILE_DIM),
                     (int)std::floor(std::max(pos.y, 0.f) / TILE_DIM)};
}
constexpr ChunkCoord chunkCoordAt(const utils::Vector2f &pos)
{
    return ChunkCoord{(int)std::floor((pos.x) / CHUNK_DIM),
                      (int)std::floor((pos.y) / CHUNK_DIM)};
}

using Map = MapT<Tile>;
extern Map g_map;

bool loadChunk(ChunkCoord chunk_coord, MapChunk &chunk);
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

template <class TileTypeData, class Fn>
void forEachInRect(MapT<TileTypeData> &map, TileCoord lower_left, TileCoord rect_size, Fn callback)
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
template <class MapTileType, class Fn>
void forEachTile(MapT<MapTileType> &map, Fn callback)
{
    for (uint32_t iy = 0; iy < map.map_size.y; ++iy)
    {
        for (uint32_t ix = 0; ix < map.map_size.x; ++ix)
        {
            callback(map, TileCoord{ix, iy});
        }
    }
}

template <class MapTileType, class Fn>
void forEachTile(const MapT<MapTileType> &map, Fn callback)
{
    for (uint32_t iy = 0; iy < map.map_size.y; ++iy)
    {
        for (uint32_t ix = 0; ix < map.map_size.x; ++ix)
        {
            callback(map, TileCoord{ix, iy});
        }
    }
}

template <class MapTileType, class Fn>
void forEachChunk(MapT<MapTileType> &map, Fn callback)
{
    for (auto &chunk : map.chunks)
    {
        callback(chunk.tiles);
    }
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

struct NavCell
{
    uint32_t data;
};
