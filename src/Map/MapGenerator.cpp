#include "MapGenerator.h"

#include <functional>
#include <unordered_set>
#include <unordered_map>

#include "Utils/RandomTools.h"
#include "Simplex.h"

using Vec2 = utils::Vector2f;

struct osn_context *ctx = nullptr;
namespace world_gen
{
    WorldGenerationProperties g_world_gen_properties;
}

void addNodes(MapChunk &chunk, ChunkInfo info, utils::Vector2f planet_center, float planet_radius);

static void generatePlanet(Vec2 planet_center,
                           float planet_radius);

static std::pair<MapChunk, ChunkInfo> generateCave(ChunkCoord coord,
                                                   Vec2 planet_center,
                                                   float planet_radius,
                                                   float cave_dimension,
                                                   float threshold)
{
    Vec2 chunk_center = CHUNK_DIM * Vec2{coord} + TILE_DIM * Vec2{CHUNK_SIZE / 2 + 0.5f, CHUNK_SIZE / 2 + 0.5f};
    MapChunk chunk;
    ChunkInfo info;
    info.coords = coord;

    chunk.tiles.fill({.type = TileType::Rock});

    float cave_size = cave_dimension;
    info.coords = coord;
    for (int xi = 0; xi < CHUNK_SIZE; ++xi)
    {
        for (int yi = 0; yi < CHUNK_SIZE; ++yi)
        {
            Vec2 center = CHUNK_DIM * Vec2{coord} + TILE_DIM * Vec2{xi + 0.5f, yi + 0.5f};
            float dist_to_center = utils::dist(center, planet_center);

            float value = open_simplex_noise2(ctx, (double)center.x / (cave_size), (double)center.y / (cave_size));
            // value += 0.5 * open_simplex_noise2(ctx, 2. * (double)center.x / (cave_size) + 0.5f, 2. * (double)center.y / (cave_size) + 0.1f);

            TileType &tile_type = chunk.tiles.at(yi * CHUNK_SIZE + xi).type;
            if (tile_type == TileType::Rock &&
                value < threshold)

            {
                tile_type = TileType::None;
            }
            else if (tile_type != TileType::Rock && value > threshold)
            {
                tile_type = TileType::Rock;
            }
            if (dist_to_center > planet_radius)
            {
                tile_type = TileType::None;
            }
        }
    }

    addNodes(chunk, info, chunk_center, CHUNK_DIM);

    return {chunk, info};
}

void addNodes(MapChunk &chunk, ChunkInfo info, utils::Vector2f planet_center, float planet_radius)
{
    Vec2 chunk_ll = CHUNK_DIM * Vec2{info.coords.x, info.coords.y};
    Vec2 chunk_center = chunk_ll + Vec2{CHUNK_DIM / 2.f};

    struct VeinNode
    {
        Vec2 asdd;
    };
    struct BlopNode
    {
        Vec2 center;
        std::function<int(int)> line_generator;
        std::function<utils::Vector2f(int i)> pos_generator;
        std::function<bool(utils::Vector2f, utils::Vector2f, float)> shape_generator;
        int total_count = 1000;
        float min_distance = TILE_DIM * 10;
        TileType type;
    };

    std::vector<BlopNode> nodes;
    nodes.push_back(BlopNode{
        .center = planet_center,
        .pos_generator = [=](int i)
        { return utils::randomPosInBox(chunk_center - Vec2{CHUNK_DIM / 2.f}, Vec2{CHUNK_DIM}); },
        .shape_generator = [=](utils::Vector2f pos, utils::Vector2f node_pos, float node_size) -> bool
        {
            float distance = utils::dist(pos, node_pos);
            float perturb = 2.f * TILE_DIM * open_simplex_noise2(ctx, pos.x / (0.3 * node_size), pos.y / (0.3 * node_size));
            return distance + perturb < node_size;
        },
        .total_count = 20,
        .type = TileType::Gold});
    nodes.push_back(BlopNode{
        .center = planet_center,
        .pos_generator = [=](int i)
        { return utils::randomPosInBox(chunk_center - Vec2{CHUNK_DIM / 2.f}, Vec2{CHUNK_DIM}); },
        .shape_generator = [=](utils::Vector2f pos, utils::Vector2f node_pos, float node_size) -> bool
        {
            float distance = utils::dist(pos, node_pos);
            float perturb = TILE_DIM * open_simplex_noise2(ctx, pos.x / (1.3 * node_size), pos.y / (1.3 * node_size));
            return distance + perturb < node_size;
        },
        .total_count = 15,
        .min_distance = TILE_DIM * 20.f,
        .type = TileType::Uranium});

    for (BlopNode &node : nodes)
    {
        for (int i = 0; i < node.total_count; ++i)
        {
            Vec2 node_pos = node.pos_generator(i);
            float node_size = utils::randf(TILE_DIM * 1.f, TILE_DIM * 3.f);

            utils::Vector2i node_tile_coord = tileCoordAt(node_pos);
            utils::Vector2i chunk_tile_coord = CHUNK_SIZE * info.coords;
            int dx = std::floor(2 * node_size / TILE_DIM);
            for (int diy = -dx / 2; diy <= dx / 2; ++diy)
            {

                for (int dix = -dx / 2; dix <= dx / 2; ++dix)
                {
                    Vec2 tile_pos = node_pos + TILE_DIM * Vec2{dix, diy};

                    utils::Vector2i tile_coord = TileCoord{
                        node_tile_coord.x + dix,
                        node_tile_coord.y + diy,
                    };
                    if (tile_coord.x / CHUNK_SIZE != info.coords.x ||
                        tile_coord.y / CHUNK_SIZE != info.coords.y)
                    {
                        continue;
                    }
                    tile_coord -= chunk_tile_coord;
                    std::size_t tile_id = tile_coord.x + tile_coord.y * CHUNK_SIZE;
                    if (node.shape_generator(tile_pos, node_pos, node_size) &&
                        chunk.tiles.at(tile_id).type == TileType::Rock)
                    {
                        chunk.tiles.at(tile_id).type = node.type;
                    }
                }
            }
        }
    }
}

void addNodes(Map &g_map)
{
    struct BlopNode
    {
        std::function<int(int)> line_generator;
        std::function<utils::Vector2f(int i)> pos_generator;
        std::function<bool(utils::Vector2f, utils::Vector2f, float)> shape_generator;
        int total_count = 1000;
        float min_distance = TILE_DIM * 10;
        TileType type;
    };

    std::vector<BlopNode> nodes;
    nodes.push_back(BlopNode{
        .pos_generator = [=](int i)
        { return utils::randomPosInBox(Vec2{0.}, Vec2{WORLD_DIM}); },
        .shape_generator = [=](utils::Vector2f pos, utils::Vector2f node_pos, float node_size) -> bool
        {
            float distance = utils::dist(pos, node_pos);
            float perturb = 2.f * TILE_DIM * open_simplex_noise2(ctx, pos.x / (0.3 * node_size), pos.y / (0.3 * node_size));
            return distance + perturb < node_size;
        },
        .total_count = 20,
        .type = TileType::Gold});
    nodes.push_back(BlopNode{
        .pos_generator = [=](int i)
        { return utils::randomPosInBox(Vec2{0.}, Vec2{WORLD_DIM}); },
        .shape_generator = [=](utils::Vector2f pos, utils::Vector2f node_pos, float node_size) -> bool
        {
            float distance = utils::dist(pos, node_pos);
            float perturb = TILE_DIM * open_simplex_noise2(ctx, pos.x / (1.3 * node_size), pos.y / (1.3 * node_size));
            return distance + perturb < node_size;
        },
        .total_count = 15,
        .min_distance = TILE_DIM * 20.f,
        .type = TileType::Uranium});

    for (BlopNode &node : nodes)
    {
        for (int i = 0; i < node.total_count; ++i)
        {
            Vec2 node_pos = node.pos_generator(i);
            float node_size = utils::randf(TILE_DIM * 1.f, TILE_DIM * 3.f);

            utils::Vector2i node_tile_coord = tileCoordAt(node_pos);
            int dx = std::floor(2 * node_size / TILE_DIM);
            for (int diy = -dx / 2; diy <= dx / 2; ++diy)
            {
                for (int dix = -dx / 2; dix <= dx / 2; ++dix)
                {
                    Vec2 tile_pos = node_pos + TILE_DIM * Vec2{dix, diy};

                    utils::Vector2i tile_coord = TileCoord{
                        node_tile_coord.x + dix,
                        node_tile_coord.y + diy,
                    };
                    if (node.shape_generator(tile_pos, node_pos, node_size) &&
                        g_map.isInside(tile_coord) &&
                        g_map.tileAt(tile_coord).type == TileType::Rock)
                    {
                        g_map.tileAt(tile_coord).type = node.type;
                    }
                }
            }
        }
    }
}

void generateWorld()
{
    constexpr int CHUNK_COUNT = CHUNKS_IN_MAP_COUNT;
    constexpr int CENTER_CHUNK = chunkCoordAt(WORLD_CENTER).x;

    utils::Vector2f planet_center = WORLD_CENTER;
    float planet_radius = 1000. * CHUNKS_IN_MAP_COUNT * CHUNK_DIM * 0.48f;

    open_simplex_noise(utils::randi(10000), &ctx);

    for (int ix = 0; ix < CHUNK_COUNT; ++ix)
    {
        for (int iy = 0; iy < CHUNK_COUNT; ++iy)
        {
            MapChunk chunk;
            ChunkInfo info;
            ChunkCoord coords = {ix, iy};
            chunk = generateCave(coords,
                                 planet_center,
                                 planet_radius,
                                 world_gen::g_world_gen_properties.cave_size,
                                 world_gen::g_world_gen_properties.threshold)
                        .first;

            info.coords = coords;
            saveChunk(chunk, coords);
        }
    }
}

template <class Callback>
void forEachTile(Callback callback)
{

    for (ChunkId chunk_id = 0; chunk_id < g_map.chunks.size(); ++chunk_id)
    {
        MapChunk &chunk = g_map.chunks.at(chunk_id);
        ChunkCoord chunk_coords = g_map.chunks_info.at(chunk_id).coords;
        for (int yi = 0; yi < CHUNK_SIZE; ++yi)
        {
            for (int xi = 0; xi < CHUNK_SIZE; ++xi)
            {
                TileCoord tile_coord = {chunk_coords.x * CHUNK_SIZE + xi, chunk_coords.y * CHUNK_SIZE + yi};
                callback(tile_coord);
            }
        }
    }
}

bool inInterior(TileCoord p)
{
    return p.x >= 1 &&
           p.y >= 1 &&
           p.x < g_map.map_size.x - 1 &&
           p.y < g_map.map_size.y - 1;
}

struct Neighbors
{
    const Tile &l;
    const Tile &r;
    const Tile &d;
    const Tile &u;
    bool l_none;
    bool r_none;
    bool d_none;
    bool u_none;
};

Neighbors neighborsOf(const Map &map, TileCoord p)
{
    TileCoord left_pos = {p.x - 1, p.y};
    TileCoord right_pos = {p.x + 1, p.y};
    TileCoord down_pos = {p.x, p.y - 1};
    TileCoord up_pos = {p.x, p.y + 1};

    const Tile &l = map.tileAt(left_pos);
    const Tile &r = map.tileAt(right_pos);
    const Tile &d = map.tileAt(down_pos);
    const Tile &u = map.tileAt(up_pos);

    return Neighbors{
        l, r, d, u,
        l.type == TileType::None,
        r.type == TileType::None,
        d.type == TileType::None,
        u.type == TileType::None};
}

// Writes type/dir and reports whether anything actually changed.
bool setTile(Tile &t, TileType type, TileDir dir)
{
    if (t.type == type && t.dir == dir)
    {
        return false;
    }
    t.type = type;
    t.dir = dir;
    return true;
}

static void removePointyCorners()
{
    const Map old_map = g_map;
    forEachTile([&](TileCoord pos)
                {
        if (!inInterior(pos))
        {
            return;
        }
 
        Tile &c = g_map.tileAt(pos);
        const Neighbors n = neighborsOf(old_map, pos);
 
        bool open_ok;
        bool support_ok;
        switch (c.dir)
        {
        case TileDir::UpRight:
            open_ok = n.u_none && n.r_none;
            support_ok = n.l.dir == TileDir::Center && n.d.dir == TileDir::Center;
            break;
        case TileDir::UpLeft:
            open_ok = n.u_none && n.l_none;
            support_ok = n.r.dir == TileDir::Center && n.d.dir == TileDir::Center;
            break;
        case TileDir::DownLeft:
            open_ok = n.d_none && n.l_none;
            support_ok = n.r.dir == TileDir::Center && n.u.dir == TileDir::Center;
            break;
        case TileDir::DownRight:
            open_ok = n.d_none && n.r_none;
            support_ok = n.l.dir == TileDir::Center && n.u.dir == TileDir::Center;
            break;
        default:
            return;
        }
 
        if (!open_ok)
        {
            setTile(c, TileType::Rock, TileDir::Center);
        }
        else if (!support_ok)
        {
            setTile(c, TileType::None, TileDir::Center);
        } });
}

// Removes one-tile-thick walls and fills one-tile-wide gaps.
// Returns true if any tile changed.
bool removeTightHalls()
{
    const Map old_map = g_map;
    bool changed = false;

    forEachTile([&](TileCoord pos)
                {
        if (!inInterior(pos))
        {
            return;
        }
 
        Tile &c = g_map.tileAt(pos);
        const Neighbors n = neighborsOf(old_map, pos);
 
        const bool thin = (n.u_none && n.d_none) || (n.l_none && n.r_none);
        const bool pinched = (!n.u_none && !n.d_none) || (!n.l_none && !n.r_none);
 
        if (c.type != TileType::None)
        {
            // If the tile is both thin and pinched, clearing it would just get
            // it refilled, so leave it (and its original type/dir) alone.
            if (thin && !pinched)
            {
                changed |= setTile(c, TileType::None, TileDir::Center);
            }
        }
        else if (pinched)
        {
            changed |= setTile(c, TileType::Rock, TileDir::Center);
        } });

    return changed;
}

void smoothWorld()
{
    Map old_map = g_map;
    for (ChunkId chunk_id = 0; chunk_id < g_map.chunks.size(); ++chunk_id)
    {
        MapChunk &old_chunk = old_map.chunks.at(chunk_id);
        MapChunk &chunk = g_map.chunks.at(chunk_id);
        ChunkCoord chunk_coord = g_map.chunkCoord(chunk_id);
        for (int yi = 0; yi < CHUNK_SIZE; ++yi)
        {
            for (int xi = 0; xi < CHUNK_SIZE; ++xi)
            {
                TileCoord center_pos = {chunk_coord.x * CHUNK_SIZE + xi, chunk_coord.y * CHUNK_SIZE + yi};
                TileCoord left_pos = {center_pos.x - 1, center_pos.y};
                TileCoord right_pos = {center_pos.x + 1, center_pos.y};
                TileCoord down_pos = {center_pos.x, center_pos.y - 1};
                TileCoord up_pos = {center_pos.x, center_pos.y + 1};

                if (center_pos.x <= 0 ||
                    center_pos.y <= 0 ||
                    center_pos.x >= (CHUNKS_IN_MAP_COUNT)*CHUNK_SIZE - 1 ||
                    center_pos.y >= (CHUNKS_IN_MAP_COUNT)*CHUNK_SIZE - 1)
                {
                    continue;
                }

                Tile &c = g_map.tileAt(center_pos);
                Tile &l = old_map.tileAt(left_pos);
                Tile &r = old_map.tileAt(right_pos);
                Tile &d = old_map.tileAt(down_pos);
                Tile &u = old_map.tileAt(up_pos);
                bool l_none = l.type == TileType::None;
                bool r_none = r.type == TileType::None;
                bool u_none = u.type == TileType::None;
                bool d_none = d.type == TileType::None;
                if (c.type != TileType::None && c.dir == TileDir::Center)
                {
                    if (u_none && r_none && !d_none && !l_none)
                    {
                        c.dir = TileDir::UpRight;
                        c.type = TileType::Rock;
                    }
                    if (u_none && l_none && !d_none && !r_none)
                    {
                        c.dir = TileDir::UpLeft;
                        c.type = TileType::Rock;
                    }
                    if (d_none && r_none && !u_none && !l_none)
                    {
                        c.dir = TileDir::DownRight;
                        c.type = TileType::Rock;
                    }
                    if (d_none && l_none && !u_none && !r_none)
                    {
                        c.dir = TileDir::DownLeft;
                        c.type = TileType::Rock;
                    }
                }
            }
        }
    }

    removeTightHalls();
    removePointyCorners();
}

static void generatePlanet(Vec2 planet_center, float planet_radius)
{

    uint32_t dx = std::floor(planet_radius / TILE_DIM);
    TileCoord planet_center_tile_coord = tileCoordAt(planet_center);
    TileCoord tile_lower_left = planet_center_tile_coord - dx;

    for (uint32_t ty = tile_lower_left.y; ty <= tile_lower_left.y + dx; ++ty)
    {
        for (uint32_t tx = tile_lower_left.x; tx <= tile_lower_left.x + dx; ++tx)
        {
            Vec2 center = TILE_DIM * Vec2{tx + 0.5f, ty + 0.5f};
            if (utils::norm2(center - planet_center) > planet_radius * planet_radius)
            {
                getTileAt(TileCoord{tx, ty}).type = TileType::None;
            }
        }
    }
}

void generateMap(utils::Vector2u map_size)
{
    g_map.map_size = map_size;

    constexpr int CHUNK_COUNT = CHUNKS_IN_MAP_COUNT;
    constexpr int CENTER_CHUNK = chunkCoordAt(WORLD_CENTER).x;

    open_simplex_noise(utils::randi(10000), &ctx);

    float cave_size = world_gen::g_world_gen_properties.cave_size;
    float threshold = world_gen::g_world_gen_properties.threshold;

    for (int ix = 0; ix < CHUNKS_IN_MAP_COUNT; ++ix)
    {
        for (int iy = 0; iy < CHUNKS_IN_MAP_COUNT; ++iy)
        {
            ChunkId chunk_id = ix + iy * CHUNKS_IN_MAP_COUNT;
            g_map.chunks_info[chunk_id].coords = {ix, iy};
        }
    }

    for (int ix = 0; ix < map_size.x; ++ix)
    {
        for (int iy = 0; iy < map_size.y; ++iy)
        {

            TileCoord coord = {ix, iy};
            Vec2 tile_center = Vec2{coord} * TILE_DIM;
            float dist_to_center = utils::dist(tile_center, WORLD_CENTER);
            float value = open_simplex_noise2(ctx, (double)tile_center.x / (cave_size), (double)tile_center.y / (cave_size));
            // value += 0.5 * open_simplex_noise2(ctx, 2. * (double)center.x / (cave_size) + 0.5f, 2. * (double)center.y / (cave_size) + 0.1f);

            TileType tile_type;
            if (value < threshold)
            {
                tile_type = TileType::None;
            }
            else if (value > threshold)
            {
                tile_type = TileType::Rock;
            }

            ChunkId chunk_id = ix + iy * CHUNKS_IN_MAP_COUNT;

            g_map.tileAt(coord) = Tile{.type = tile_type};
        }
    }

    addNodes(g_map);

    // uint32_t dx = std::floor(planet_radius / TILE_DIM);
    // TileCoord planet_center_tile_coord = tileCoordAt(planet_center);
    // TileCoord tile_lower_left = planet_center_tile_coord - dx;

    // for (uint32_t ty = tile_lower_left.y; ty <= tile_lower_left.y + dx; ++ty)
    // {
    //     for (uint32_t tx = tile_lower_left.x; tx <= tile_lower_left.x + dx; ++tx)
    //     {
    //         Vec2 center = TILE_DIM * Vec2{tx + 0.5f, ty + 0.5f};
    //         if (utils::norm2(center - planet_center) > planet_radius * planet_radius)
    //         {
    //             getTileAt(TileCoord{tx, ty}).type = TileType::None;
    //         }
    //     }
    // }
}

std::vector<TileCoord> getAllInSameComponent(TileCoord seed)
{
    TileType component_type = g_map.tileAt(seed).type;
    std::vector<TileCoord> coords;

    std::unordered_set<uint32_t> visited;

    std::deque<TileCoord> to_visit;
    to_visit.emplace_back(seed);
    while (!to_visit.empty())
    {
        TileCoord coord = to_visit.front();
        to_visit.pop_front();

        uint32_t tile_id = g_map.tileId(coord);
        visited.insert(tile_id);

        coords.push_back(coord);

        TileCoord right = {coord.x + 1, coord.y + 0};
        TileCoord left = {coord.x - 1, coord.y + 0};
        TileCoord up = {coord.x + 0, coord.y + 1};
        TileCoord down = {coord.x + 0, coord.y - 1};
        if (g_map.contains(right) && g_map.tileAt(right).type == component_type && !visited.contains(g_map.tileId(right)))
        {
            to_visit.push_back(right);
        }
        if (g_map.contains(left) && g_map.tileAt(left).type == component_type && !visited.contains(g_map.tileId(left)))
        {
            to_visit.push_back(left);
        }
        if (g_map.contains(up) && g_map.tileAt(up).type == component_type && !visited.contains(g_map.tileId(up)))
        {
            to_visit.push_back(up);
        }
        if (g_map.contains(down) && g_map.tileAt(down).type == component_type && !visited.contains(g_map.tileId(down)))
        {
            to_visit.push_back(down);
        }
    }

    return coords;
}

std::vector<TileCoord> getSurfaceOfSameComponent(TileCoord seed, uint32_t thickness)
{
    using LevelId = uint32_t;

    TileType component_type = g_map.tileAt(seed).type;
    std::vector<TileCoord> coords;

    std::unordered_map<uint32_t, LevelId> visited_lvl;

    //! extract outer edge
    std::deque<std::pair<TileCoord, LevelId>> to_visit_surface;
    std::deque<std::pair<TileCoord, LevelId>> to_visit;
    to_visit.emplace_back(seed, 0);
    while (!to_visit.empty())
    {
        auto [coord, level] = to_visit.front();
        to_visit.pop_front();

        uint32_t tile_id = g_map.tileId(coord);
        visited_lvl[tile_id] = level;

        std::array<TileCoord, 4> neighbour_coords = {
            TileCoord{coord.x + 1, coord.y + 0},
            {coord.x - 1, coord.y + 0},
            {coord.x + 0, coord.y + 1},
            {coord.x + 0, coord.y - 1}};
        bool is_surface = false;
        for (TileCoord neighbour : neighbour_coords)
        {
            if (g_map.contains(neighbour) && g_map.tileAt(neighbour).type == component_type && !visited_lvl.contains(g_map.tileId(neighbour)))
            {
                to_visit.emplace_back(neighbour, level + 1);
            }
            if (g_map.contains(neighbour) && g_map.tileAt(neighbour).type != component_type && !visited_lvl.contains(g_map.tileId(neighbour)))
            {
                is_surface = true;
            }
        }
        if (is_surface)
        {
            to_visit_surface.emplace_back(coord, 0);
        }
    }

    visited_lvl.clear();
    while (!to_visit_surface.empty())
    {
        auto [coord, level] = to_visit_surface.front();
        to_visit_surface.pop_front();
        if (level >= thickness)
        {
            continue;
        }

        uint32_t tile_id = g_map.tileId(coord);
        visited_lvl[tile_id] = level;

        coords.push_back(coord);

        std::array<TileCoord, 4> neighbour_coords = {
            TileCoord{coord.x + 1, coord.y + 0},
            {coord.x - 1, coord.y + 0},
            {coord.x + 0, coord.y + 1},
            {coord.x + 0, coord.y - 1}};
        bool is_surface = false;
        for (TileCoord neighbour : neighbour_coords)
        {
            if (g_map.contains(neighbour) && g_map.tileAt(neighbour).type == component_type && !visited_lvl.contains(g_map.tileId(neighbour)))
            {
                to_visit.emplace_back(neighbour, level + 1);
            }
        }
    }

    return coords;
}

namespace world_gen
{
    void removeInside(TileCoord seed, uint32_t thickness)
    {
        using LevelId = uint32_t;

        TileType component_type = g_map.tileAt(seed).type;
        if (component_type == TileType::None)
        {
            return;
        }
        std::vector<TileCoord> coords;

        std::unordered_map<uint32_t, LevelId> visited_lvl;

        //! extract outer edge
        std::deque<std::pair<TileCoord, LevelId>> to_visit_surface;
        std::deque<std::pair<TileCoord, LevelId>> to_visit;
        to_visit.emplace_back(seed, 0);
        visited_lvl[g_map.tileId(seed)] = 0;
        while (!to_visit.empty())
        {
            auto [coord, level] = to_visit.front();
            to_visit.pop_front();

            std::array<TileCoord, 4> neighbour_coords = {
                TileCoord{coord.x + 1, coord.y + 0},
                {coord.x - 1, coord.y + 0},
                {coord.x + 0, coord.y + 1},
                {coord.x + 0, coord.y - 1}};
            bool is_surface = false;
            for (TileCoord neighbour : neighbour_coords)
            {
                bool neighbour_shares_component = g_map.tileAt(neighbour).type == component_type;
                if (g_map.contains(neighbour) && !visited_lvl.contains(g_map.tileId(neighbour)))
                {
                    if (neighbour_shares_component)
                    {
                        to_visit.emplace_back(neighbour, level + 1);
                        visited_lvl[g_map.tileId(neighbour)] = level + 1;
                    }
                    else
                    {
                        is_surface = true;
                    }
                }
            }
            if (is_surface)
            {
                to_visit_surface.emplace_back(coord, 0);
            }
        }

        visited_lvl.clear();
        while (!to_visit_surface.empty())
        {
            auto [coord, level] = to_visit_surface.front();
            to_visit_surface.pop_front();
            if(visited_lvl.contains(g_map.tileId(coord)))
            {
                continue;
            }
            if (level >= thickness)
            {
                g_map.setTileAt(coord, TileType::None);
            }

            visited_lvl[g_map.tileId(coord)] = level;

            uint32_t tile_id = g_map.tileId(coord);

            coords.push_back(coord);

            std::array<TileCoord, 4> neighbour_coords = {
                TileCoord{coord.x + 1, coord.y + 0},
                {coord.x - 1, coord.y + 0},
                {coord.x + 0, coord.y + 1},
                {coord.x + 0, coord.y - 1}};
            bool is_surface = false;
            for (TileCoord neighbour : neighbour_coords)
            {
                if (g_map.contains(neighbour) &&  g_map.tileAt(neighbour).type == component_type)
                {
                    to_visit_surface.emplace_back(neighbour, level + 1);
                }
            }
        }
    }

}; // namespace world_gen