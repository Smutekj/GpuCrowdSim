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
    TileCoord left_pos = {p.x - 1u, p.y};
    TileCoord right_pos = {p.x + 1u, p.y};
    TileCoord down_pos = {p.x, p.y - 1u};
    TileCoord up_pos = {p.x, p.y + 1u};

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
 
        bool open_ok = true;
        bool support_ok = true;
        switch (c.dir)
        {
        case TileDir::UpRight:
            open_ok = n.u_none && n.r_none;
            // support_ok = n.l.dir == TileDir::Center && n.d.dir == TileDir::Center;
            break;
        case TileDir::UpLeft:
            open_ok = n.u_none && n.l_none;
            // support_ok = n.r.dir == TileDir::Center && n.d.dir == TileDir::Center;
            break;
        case TileDir::DownLeft:
            open_ok = n.d_none && n.l_none;
            // support_ok = n.r.dir == TileDir::Center && n.u.dir == TileDir::Center;
            break;
        case TileDir::DownRight:
            open_ok = n.d_none && n.r_none;
            // support_ok = n.l.dir == TileDir::Center && n.u.dir == TileDir::Center;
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

    forEachTile([&](TileCoord pos)
                {
        if (!inInterior(pos))
        {
            return;
        }
 
        auto is_full = [](Tile t)
        {
            return t.dir == TileDir::Center && t.type != TileType::None;
        };
        Tile &c = g_map.tileAt(pos);
        const Neighbors n = neighborsOf(old_map, pos);
 
        bool is_supported = true;
        switch (c.dir)
        {
        case TileDir::UpRight:
            is_supported = is_full(n.l) && is_full(n.d);
            break;
        case TileDir::UpLeft:
            is_supported = is_full(n.r) && is_full(n.d);
            break;
        case TileDir::DownRight:
            is_supported = is_full(n.l) && is_full(n.u);
            break;
        case TileDir::DownLeft:
            is_supported = is_full(n.r) && is_full(n.u);
            break;
        default:
            return;
        }
        if(c.dir == TileDir::UpLeft && n.d.type != TileType::Rock)
        {
            setTile(c, TileType::None, TileDir::Center);
        }
 
        if (!is_supported)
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

    g_map.updateOnGpu();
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

    // addNodes(g_map);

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

std::vector<TileCoord> extractEdgeTiles(TileCoord seed, uint32_t thickness)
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

std::vector<Vec2> connectStraightSegments(const std::vector<Vec2> &path)
{
    std::vector<Vec2> new_path;

    new_path.push_back(path.at(0));
    for (std::size_t i = 2; i < path.size() + 1; ++i)
    {
        Vec2 v1 = path.at((i - 1) % path.size()) - path.at(i - 2);
        Vec2 v2 = path.at(i % path.size()) - path.at((i - 1) % path.size());

        float cross_v1_v2 = utils::cross(v1, v2);
        if (std::abs(cross_v1_v2) > 0.0001f)
        {
            new_path.push_back(path.at(i - 1));
        }
    }

    return new_path;
}
std::vector<Vertex> getPathMeshCircular(const std::vector<Vec2> &path, float width, float radius, Color c_in1, Color c_in2, Color c_out1, Color c_out2)
{
    Color c = {1, 1, 1, 1};
    std::size_t point_count = path.size();
    if (point_count <= 1)
    {
        return {};
    }
    std::vector<Vertex> triangle_verts;

    auto perp = [](const Vec2 &v)
    {
        return Vec2{v.y, -v.x};
    };
    auto pathCoords = [](const Vec2 &path_start, const Vec2 &path_dir, const Vec2 &v)
    {
        Vec2 dr = v - path_start;
        float x_path = utils::dot(path_dir, dr);
        return Vec2{x_path, utils::norm(dr - x_path * path_dir)};
    };
    Vec2 path_dir = path.at(1) - path.at(0);
    float segment_length = utils::norm(path_dir);
    path_dir /= segment_length;
    triangle_verts.emplace_back(path.at(0) - perp(path_dir) * width, c, Vec2{0.f, -width});
    triangle_verts.emplace_back(path.at(1) - perp(path_dir) * width, c, Vec2{segment_length, -width});
    triangle_verts.emplace_back(path.at(0) + perp(path_dir) * width, c, Vec2{0.f, width});
    triangle_verts.emplace_back(path.at(0) + perp(path_dir) * width, c, Vec2{0.f, width});
    triangle_verts.emplace_back(path.at(1) - perp(path_dir) * width, c, Vec2{segment_length, -width});
    triangle_verts.emplace_back(path.at(1) + perp(path_dir) * width, c, Vec2{segment_length, width});

    std::size_t rounding_tris_count = 8;

    float traverse_dist = segment_length;
    for (std::size_t i = 2; i < path.size() + 1; ++i)
    {
        Vec2 v1 = path.at((i - 1) % path.size()) - path.at(i - 2);
        Vec2 v2 = path.at(i % path.size()) - path.at((i - 1) % path.size());
        Vec2 p = path.at(i % path.size());
        if (i == path.size())
        {
            v2 = path.at(1) - path.at(0);
        }

        segment_length = utils::norm(v2);
        v1 /= utils::norm(v1);
        v2 /= utils::norm(v2);
        Vec2 vp1 = perp(v1);
        Vec2 vp2 = perp(v2);

        Vec2 corner_up = -vp2 * width;
        Vec2 corner_down = vp2 * width;
        //! check winding direction
        float winding_dir = utils::cross(v1, v2);
        if (std::abs(winding_dir) < 0.000001f) //! deal with straight segments
        {
            std::size_t vert_count = triangle_verts.size();
            triangle_verts.emplace_back(triangle_verts.at(vert_count - 2));
            triangle_verts.emplace_back(p - vp2 * width, c, Vec2{traverse_dist + segment_length, -width});
            triangle_verts.emplace_back(triangle_verts.at(vert_count - 1));
            triangle_verts.emplace_back(triangle_verts.at(vert_count - 1));
            triangle_verts.emplace_back(p - vp2 * width, c, Vec2{traverse_dist + segment_length, -width});
            triangle_verts.emplace_back(p + vp2 * width, c, Vec2{traverse_dist + segment_length, width});

            traverse_dist += segment_length;
            continue;
        }

        float sign = winding_dir > 0.f ? 1.f : -1.f;
        float alpha = std::atan2(std::abs(winding_dir), utils::dot(v1, v2)); // turn angle, radians, 0..pi
        float half = alpha * 0.5f;

        Vec2 corner = path.at((i - 1) % path.size());
        Vec2 bisector = (v2 - v1) / utils::norm(v2 - v1);
        Vec2 turn_center = corner + bisector * (radius / std::cos(half));

        Vec2 v_radius = sign * vp1;                             // center -> tangent point on incoming line
        float delta_angle = sign * alpha / rounding_tris_count; // signed, radians
        float r_up = radius - sign * width;                     // "up" = -perp side
        float r_down = radius + sign * width;

        // exact shortening of the straight parts (tangent length)
        float traverse_dist_correction = radius * std::tan(half);
        traverse_dist -= traverse_dist_correction;

        Vertex &prevprev_turn_up = triangle_verts.at(triangle_verts.size() - 5);
        Vertex &prev_turn_up = triangle_verts.at(triangle_verts.size() - 2);
        Vertex &prev_turn_down = triangle_verts.at(triangle_verts.size() - 1);
        prevprev_turn_up.pos = prev_turn_up.pos = turn_center + r_up * v_radius;
        prevprev_turn_up.tex_coord = prev_turn_up.tex_coord = Vec2{traverse_dist, -width};
        prev_turn_down.pos = turn_center + r_down * v_radius;
        prev_turn_down.tex_coord = Vec2{traverse_dist, width};

        for (std::size_t tri_ind = 0; tri_ind < rounding_tris_count; ++tri_ind)
        {

            float traverse_dist_change = radius * std::abs(utils::radians(delta_angle));
            Vec2 v_radius_next = utils::rotate(v_radius, delta_angle);
            triangle_verts.emplace_back(turn_center + (radius - sign * width) * v_radius, c, Vec2{traverse_dist, -width});
            triangle_verts.emplace_back(turn_center + (radius - sign * width) * v_radius_next, c, Vec2{traverse_dist + traverse_dist_change, -width});
            triangle_verts.emplace_back(turn_center + (radius + sign * width) * v_radius, c, Vec2{traverse_dist, width});
            triangle_verts.emplace_back(turn_center + (radius + sign * width) * v_radius, c, Vec2{traverse_dist, width});
            triangle_verts.emplace_back(turn_center + (radius - sign * width) * v_radius_next, c, Vec2{traverse_dist + traverse_dist_change, -width});
            triangle_verts.emplace_back(turn_center + (radius + sign * width) * v_radius_next, c, Vec2{traverse_dist + traverse_dist_change, +width});
            v_radius = v_radius_next;
            traverse_dist += traverse_dist_change;
        }

        const Vertex last_turn_up = triangle_verts.at(triangle_verts.size() - 2);
        const Vertex last_turn_down = triangle_verts.at(triangle_verts.size() - 1);

        triangle_verts.emplace_back(last_turn_up);
        triangle_verts.emplace_back(p - vp2 * width, c, Vec2{traverse_dist + segment_length - traverse_dist_correction, -width});
        triangle_verts.emplace_back(last_turn_down);
        triangle_verts.emplace_back(last_turn_down);
        triangle_verts.emplace_back(p - vp2 * width, c, Vec2{traverse_dist + segment_length - traverse_dist_correction, -width});
        triangle_verts.emplace_back(p + vp2 * width, c, Vec2{traverse_dist + segment_length - traverse_dist_correction, width});

        traverse_dist += segment_length - traverse_dist_correction;
    }
    //! connect end to start
    triangle_verts.resize(triangle_verts.size() - 6);
    triangle_verts.at(0).pos = triangle_verts.at(triangle_verts.size() - 2).pos;
    triangle_verts.at(2).pos = triangle_verts.at(triangle_verts.size() - 1).pos;
    triangle_verts.at(3).pos = triangle_verts.at(triangle_verts.size() - 1).pos;

    auto setColorInner = [=](Vertex &v)
    {
        v.color = (c_in2 - c_in1) * v.tex_coord.x / traverse_dist + c_in1;
    };
    auto setColorOuter = [=](Vertex &v)
    {
        v.color = (c_out2 - c_out1) * v.tex_coord.x / traverse_dist + c_out1;
    };

    for (std::size_t i = 0; i < triangle_verts.size(); i += 6)
    {
        setColorOuter(triangle_verts.at(i + 0));
        setColorOuter(triangle_verts.at(i + 1));
        setColorInner(triangle_verts.at(i + 2));
        setColorInner(triangle_verts.at(i + 3));
        setColorOuter(triangle_verts.at(i + 4));
        setColorInner(triangle_verts.at(i + 5));
    }
    return triangle_verts;
}
struct PathMesh
{
    std::vector<Vertex> verts;
    std::vector<uint32_t> indices;
};

std::vector<Vertex> getPathMeshCircular2(const std::vector<Vec2> &path, float width, float radius,
                                         Color c_in1, Color c_in2, Color c_out1, Color c_out2)
{
    // normalise input: drop duplicate points and a repeated closing point
    std::vector<Vec2> pts;
    for (Vec2 p : path)
        if (pts.empty() || utils::norm(p - pts.back()) > 1e-6f)
            pts.push_back(p);
    if (pts.size() > 1 && utils::norm(pts.front() - pts.back()) <= 1e-6f)
        pts.pop_back();
    const size_t n = pts.size();
    if (n < 3)
        return {};

    auto perp = [](Vec2 v)
    { return Vec2{v.y, -v.x}; }; // same convention as yours
    auto left = [](Vec2 v)
    { return Vec2{-v.y, v.x}; };

    struct Station
    {
        Vec2 pos, dir;
    };
    std::vector<Station> st;
    constexpr float max_arc_step = 0.2f; // radians per arc segment

    for (size_t i = 0; i < n; ++i)
    {
        Vec2 prev = pts[(i + n - 1) % n], p = pts[i], next = pts[(i + 1) % n];
        float len1 = utils::norm(p - prev), len2 = utils::norm(next - p);
        Vec2 d1 = (p - prev) / len1, d2 = (next - p) / len2;

        float theta = std::atan2(utils::cross(d1, d2), utils::dot(d1, d2)); // signed turn, radians
        if (std::abs(theta) < 1e-4f)
            continue; // straight: no station needed, the quad spans it

        float half = std::abs(theta) * 0.5f;
        float r = std::min(radius, 0.5f * std::min(len1, len2) / std::tan(half)); // clamp
        if (r < 1e-4f)                                                            // degenerate / hairpin: plain bevel
        {
            st.push_back({p, d1});
            st.push_back({p, d2});
            continue;
        }

        float s = theta > 0.f ? 1.f : -1.f;
        Vec2 a = p - d1 * (r * std::tan(half)); // tangent point on incoming segment
        Vec2 center = a + s * left(d1) * r;

        int steps = std::max(1, (int)std::ceil(std::abs(theta) / max_arc_step));
        for (int k = 0; k <= steps; ++k)
        {
            float ang = theta * k / steps, cs = std::cos(ang), sn = std::sin(ang);
            Vec2 d{d1.x * cs - d1.y * sn, d1.x * sn + d1.y * cs};
            st.push_back({center - s * left(d) * r, d});
        }
    }

    const size_t m = st.size();
    if (m < 2)
        return {};

    // cumulative distance, last entry closes the loop back to station 0
    std::vector<float> dist(m + 1, 0.f);
    for (size_t k = 1; k <= m; ++k)
        dist[k] = dist[k - 1] + utils::norm(st[k % m].pos - st[k - 1].pos);
    const float total = dist[m];

    PathMesh mesh;
    mesh.verts.reserve(2 * (m + 1));
    mesh.indices.reserve(6 * m);
    for (size_t k = 0; k <= m; ++k) // k == m duplicates station 0 so the UV seam is clean
    {
        const Station &s = st[k % m];
        float u = dist[k], f = u / total;
        Vec2 off = perp(s.dir) * width;
        mesh.verts.emplace_back(s.pos - off, (c_out2 - c_out1) * f + c_out1, Vec2{u, -width});
        mesh.verts.emplace_back(s.pos + off, (c_in2 - c_in1) * f + c_in1, Vec2{u, width});
    }
    for (uint32_t k = 0; k < m; ++k)
    {
        uint32_t a = 2 * k, b = a + 1, c = a + 2, d = a + 3;
        mesh.indices.insert(mesh.indices.end(), {a, c, b, b, c, d}); // same winding as yours
    }

    struct Pair
    {
        Vertex out, in;
    };
    std::vector<Pair> rib;
    rib.reserve(m + 1);
    for (size_t k = 0; k <= m; ++k) // k == m repeats station 0 for a clean UV seam
    {
        const Station &s = st[k % m];
        float u = dist[k], f = u / total;
        Vec2 off = perp(s.dir) * width;
        rib.push_back({
            Vertex(s.pos - off, (c_out2 - c_out1) * f + c_out1, Vec2{u, -width}),
            Vertex(s.pos + off, (c_in2 - c_in1) * f + c_in1, Vec2{u, width}),
        });
    }

    // expand each quad into two triangles
    std::vector<Vertex> tris;
    tris.reserve(6 * m);
    for (size_t k = 0; k < m; ++k)
    {
        const Pair &a = rib[k], &b = rib[k + 1];
        tris.push_back(a.out);
        tris.push_back(b.out);
        tris.push_back(a.in);

        tris.push_back(a.in);
        tris.push_back(b.out);
        tris.push_back(b.in);
    }
    return tris;
}

std::vector<TileCoord> extractOuterEdge(TileCoord seed)
{
    using LevelId = uint32_t;
    TileType component_type = g_map.tileAt(seed).type;
    if (component_type == TileType::None)
    {
        return {};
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
                    if (std::count(begin(coords), end(coords), coord) == 0)
                    {
                        coords.push_back(coord);
                    }
                }
            }
        }
        if (is_surface)
        {
            to_visit_surface.emplace_back(coord, 0);
        }
    }
    return coords;
}

static uint64_t to_id(TileCoord coord)
{
    return (uint64_t)coord.x | ((uint64_t)coord.y << 32);
}

std::vector<Vec2> extractBorder(TileCoord coord)
{
    TileType inside_type = g_map.tileAt(coord).type;
    std::vector<TileCoord> edge_tile_coords = extractOuterEdge(coord);
    if (edge_tile_coords.empty())
    {
        return {};
    }

    std::unordered_set<uint64_t> edge_tile_set;
    std::for_each(begin(edge_tile_coords), end(edge_tile_coords), [&](TileCoord coord)
                  { edge_tile_set.insert(to_id(coord)); });

    struct EdgeTile
    {
        TileCoord coord;
        TileDir dir;
    };
    std::vector<EdgeTile> ordered_edge_tiles;

    auto get_dir = [=](TileCoord coord) -> TileDir
    {
        Vec2i center = {coord.x, coord.y};
        TileDir dir = g_map.tileAt(coord).dir;
        TileType c = g_map.tileAt(TileCoord{center.x + 0, center.y + 0}).type;
        TileType u = g_map.tileAt(TileCoord{center.x + 0, center.y + 1}).type;
        TileType r = g_map.tileAt(TileCoord{center.x + 1, center.y + 0}).type;
        TileType d = g_map.tileAt(TileCoord{center.x + 0, center.y - 1}).type;
        TileType l = g_map.tileAt(TileCoord{center.x - 1, center.y + 0}).type;

        assert(c == inside_type);
        if (dir != TileDir::Center)
        {
            return dir;
        }

        if (u != inside_type)
        {
            return TileDir::Up;
        }
        if (r != inside_type)
        {
            return TileDir::Right;
        }
        if (d != inside_type)
        {
            return TileDir::Down;
        }
        if (l != inside_type)
        {
            return TileDir::Left;
        }
        assert(false);
        return TileDir::Center;
    };

    TileCoord curr = edge_tile_coords.back();
    ordered_edge_tiles.push_back(EdgeTile{.coord = curr, .dir = get_dir(curr)});
    edge_tile_set.erase(to_id(curr));
    while (!edge_tile_set.empty())
    {
        //! look around curr for next connected tile
        Vec2i center = {curr.x, curr.y};
        TileDir dir = g_map.tileAt(coord).dir;
        std::array neighbours = {
            TileCoord{center.x + 0, center.y + 1},
            TileCoord{center.x + 1, center.y + 1},
            TileCoord{center.x + 1, center.y + 0},
            TileCoord{center.x + 1, center.y - 1},
            TileCoord{center.x + 0, center.y - 1},
            TileCoord{center.x - 1, center.y - 1},
            TileCoord{center.x - 1, center.y + 0},
            TileCoord{center.x - 1, center.y + 1},
        };

        for (TileCoord neighbour : neighbours)
        {
            if (edge_tile_set.contains(to_id(neighbour)))
            {
                edge_tile_set.erase(to_id(neighbour));
                ordered_edge_tiles.emplace_back(neighbour, get_dir(neighbour));
                curr = neighbour;
                break;
            }
        }
    }

    std::vector<Vec2> border_vertices;

    std::array<Vec2, 8> dir_offsets;
    dir_offsets[(int)TileDir::Up] = {TILE_DIM, TILE_DIM};
    dir_offsets[(int)TileDir::Right] = {TILE_DIM, 0.f};
    dir_offsets[(int)TileDir::Down] = {0.f, 0.f};
    dir_offsets[(int)TileDir::Left] = {0, TILE_DIM};
    dir_offsets[(int)TileDir::UpRight] = {TILE_DIM, 0.f};
    dir_offsets[(int)TileDir::UpLeft] = {TILE_DIM, TILE_DIM};
    dir_offsets[(int)TileDir::DownRight] = {0.f, 0.f};
    dir_offsets[(int)TileDir::DownLeft] = {0.f, TILE_DIM};
    for (auto [curr_coord, dir] : ordered_edge_tiles)
    {
        border_vertices.push_back(Vec2{curr_coord} * TILE_DIM + dir_offsets[(int)dir]);
    }

    return border_vertices;
}

//! this is the version AI made and it works better than mine and makes me sad :(
std::vector<std::vector<Vec2>> extractBorder2(TileCoord start)
{
    TileType type = g_map.tileAt(start).type;
    using Vert = TileCoord;
    auto vertFromId = [](uint64_t id) -> TileCoord
    {
        return TileCoord{id & (~(1lu << 32lu)), id >> 32lu};
    };

    // 1. flood fill the region (4-connected)
    std::unordered_set<uint64_t> region;
    std::vector<TileCoord> stack{start};
    while (!stack.empty())
    {
        TileCoord c = stack.back();
        stack.pop_back();
        if (g_map.tileAt(c).type != type || !region.insert(to_id(c)).second)
            continue;
        if (g_map.isInside({c.x + 1, c.y}))
            stack.push_back({c.x + 1, c.y});
        if (g_map.isInside({c.x, c.y + 1}))
            stack.push_back({c.x, c.y + 1});
        if (g_map.isInside({c.x - 1, c.y}))
            stack.push_back({c.x - 1, c.y});
        if (g_map.isInside({c.x, c.y - 1}))
            stack.push_back({c.x, c.y - 1});
    }

    // 2. directed boundary edges, CCW around the region (interior on the left)
    //    vertices are integer corners: tile (x,y) spans (x,y)..(x+1,y+1)
    std::unordered_map<uint64_t, std::vector<Vert>> next; // start vertex -> end vertices
    auto inside = [&](int x, int y)
    { return region.contains(to_id({x, y})); };
    auto add = [&](Vert a, Vert b)
    { next[to_id(a)].push_back(b); };

    for (uint64_t id : region)
    {
        int x = (int32_t)(uint32_t)id;
        int y = (int32_t)(id >> 32);
        TileDir d = g_map.tileAt(TileCoord{x, y}).dir;

        bool cutB = false, cutR = false, cutT = false, cutL = false;
        switch (d)
        {
        case TileDir::UpRight: // corner (x+1,y+1) is cut off
            cutT = cutR = true;
            add({x + 1, y}, {x, y + 1});
            break;
        case TileDir::UpLeft: // corner (x,y+1) is cut off
            cutT = cutL = true;
            add({x + 1, y + 1}, {x, y});
            break;
        case TileDir::DownRight: // corner (x+1,y) is cut off
            cutB = cutR = true;
            add({x, y}, {x + 1, y + 1});
            break;
        case TileDir::DownLeft: // corner (x,y) is cut off
            cutB = cutL = true;
            add({x, y + 1}, {x + 1, y});
            break;
        default:
            break;
        }

        if (!cutB && !inside(x, y - 1))
            add({x, y}, {x + 1, y});
        if (!cutR && !inside(x + 1, y))
            add({x + 1, y}, {x + 1, y + 1});
        if (!cutT && !inside(x, y + 1))
            add({x + 1, y + 1}, {x, y + 1});
        if (!cutL && !inside(x - 1, y))
            add({x, y + 1}, {x, y});
    }

    // 3. chain edges into closed loops
    std::vector<std::vector<Vec2>> loops;
    while (!next.empty())
    {
        auto it = next.begin();
        Vert first = vertFromId(it->first), cur = first;
        std::vector<Vec2> loop;
        do
        {
            loop.push_back(Vec2{cur.x, cur.y} * TILE_DIM);
            auto &outs = next[to_id(cur)];
            Vert n = outs.back();
            outs.pop_back();
            if (outs.empty())
                next.erase(to_id(cur));
            cur = n;
        } while (!(cur == first));
        loops.push_back(std::move(loop));
    }
    return loops;
}

std::vector<std::vector<Vec2>> extractBorders(TileType type)
{
    using Vert = TileCoord;
    auto vertFromId = [](uint64_t id) -> TileCoord
    {
        return TileCoord{id & (~(1lu << 32lu)), id >> 32lu};
    };

    // 1. flood fill the region (4-connected)
    std::unordered_set<uint64_t> region;

    for (uint32_t iy = 1; iy < g_map.map_size.y - 1; ++iy)
    {
        for (uint32_t ix = 1; ix < g_map.map_size.x - 1; ++ix)
        {
            TileCoord tile_coord = TileCoord{ix, iy};
            if (g_map.tileAt(tile_coord).type == type)
            {
                region.insert(to_id(tile_coord));
            }
        }
    }

    // 2. directed boundary edges, CCW around the region (interior on the left)
    //    vertices are integer corners: tile (x,y) spans (x,y)..(x+1,y+1)
    std::unordered_map<uint64_t, std::vector<Vert>> next; // start vertex -> end vertices
    auto inside = [&](int x, int y)
    { return region.contains(to_id({x, y})); };
    auto add = [&](Vert a, Vert b)
    { next[to_id(a)].push_back(b); };

    for (uint64_t id : region)
    {
        int x = (int32_t)(uint32_t)id;
        int y = (int32_t)(id >> 32);
        TileDir d = g_map.tileAt(TileCoord{x, y}).dir;

        bool cutB = false, cutR = false, cutT = false, cutL = false;
        switch (d)
        {
        case TileDir::UpRight: // corner (x+1,y+1) is cut off
            cutT = cutR = true;
            add({x + 1, y}, {x, y + 1});
            break;
        case TileDir::UpLeft: // corner (x,y+1) is cut off
            cutT = cutL = true;
            add({x + 1, y + 1}, {x, y});
            break;
        case TileDir::DownRight: // corner (x+1,y) is cut off
            cutB = cutR = true;
            add({x, y}, {x + 1, y + 1});
            break;
        case TileDir::DownLeft: // corner (x,y) is cut off
            cutB = cutL = true;
            add({x, y + 1}, {x + 1, y});
            break;
        default:
            break;
        }

        if (!cutB && !inside(x, y - 1))
            add({x, y}, {x + 1, y});
        if (!cutR && !inside(x + 1, y))
            add({x + 1, y}, {x + 1, y + 1});
        if (!cutT && !inside(x, y + 1))
            add({x + 1, y + 1}, {x, y + 1});
        if (!cutL && !inside(x - 1, y))
            add({x, y + 1}, {x, y});
    }

    // 3. chain edges into closed loops
    std::vector<std::vector<Vec2>> loops;
    while (!next.empty())
    {
        auto it = next.begin();
        Vert first = vertFromId(it->first);
        Vert curr = first;
        std::vector<Vec2> loop;
        do
        {
            loop.push_back(Vec2{curr.x, curr.y} * TILE_DIM);
            auto &outs = next[to_id(curr)];
            Vert n = outs.back();
            outs.pop_back();
            if (outs.empty())
                next.erase(to_id(curr));
            curr = n;
        } while (!(curr == first));
        loops.push_back(std::move(loop));
    }
    return loops;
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
            if (visited_lvl.contains(g_map.tileId(coord)))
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
                if (g_map.contains(neighbour) && g_map.tileAt(neighbour).type == component_type)
                {
                    to_visit_surface.emplace_back(neighbour, level + 1);
                }
            }
        }
    }

}; // namespace world_gen