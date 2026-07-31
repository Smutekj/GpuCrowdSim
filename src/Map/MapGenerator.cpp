#include "MapGenerator.h"

#include <functional>

#include "Utils/RandomTools.h"
#include "Simplex.h"

using Vec2 = utils::Vector2f;

struct osn_context *ctx = nullptr;

static std::pair<MapChunk, ChunkInfo> generateCave(ChunkCoord coord,
                                                   Vec2 planet_center,
                                                   float planet_radius,
                                                   float cave_dimension);
void addNodes(MapChunk &chunk, ChunkInfo info, utils::Vector2f planet_center, float planet_radius);

static void generatePlanet(Vec2 planet_center,
                           float planet_radius);

static std::pair<MapChunk, ChunkInfo> generateCave(ChunkCoord coord,
                                                   Vec2 planet_center,
                                                   float planet_radius,
                                                   float cave_dimension)
{

    open_simplex_noise(utils::randi(10000), &ctx);

    Vec2 chunk_center = CHUNK_DIM * Vec2{coord} + TILE_DIM * Vec2{CHUNK_SIZE / 2 + 0.5f, CHUNK_SIZE / 2 + 0.5f};
    MapChunk chunk;
    ChunkInfo info;
    info.coords = coord;
    addNodes(chunk, info, chunk_center, CHUNK_DIM);

    float threshold = 0.1;

    float cave_size = cave_dimension * (1.1 - utils::dist(chunk_center, planet_center) / planet_radius);
    info.coords = coord;
    for (int xi = 0; xi < CHUNK_SIZE; ++xi)
    {
        for (int yi = 0; yi < CHUNK_SIZE; ++yi)
        {
            Vec2 center = CHUNK_DIM * Vec2{coord} + TILE_DIM * Vec2{xi + 0.5f, yi + 0.5f};
            float dist_to_center = utils::dist(center, planet_center);

            float value = open_simplex_noise2(ctx, (double)center.x / (cave_size), (double)center.y / (cave_size));

            TileType &tile_type = chunk.tiles.at(yi * CHUNK_SIZE + xi).type;
            if (tile_type == TileType::None &&
                value > threshold &&
                dist_to_center < planet_radius)
            {
                tile_type = TileType::Rock;
            }
            else if (tile_type != TileType::None && value < threshold)
            {
                tile_type = TileType::None;
            }
        }
    }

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
        .total_count = 10,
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
            float node_size = utils::randf(TILE_DIM * 0.5, TILE_DIM * 2.f);

            utils::Vector2i node_tile_coord = tileCoordAt(node_pos - WORLD_CENTER);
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
                    if (node.shape_generator(tile_pos, node_pos, node_size))
                    {
                        tile_coord -= chunk_tile_coord;
                        chunk.tiles.at(tile_coord.x + tile_coord.y * CHUNK_SIZE).type = node.type;
                    }
                }
            }
        }
    }
}

void generateWorld()
{

    constexpr int CHUNK_COUNT = 20;
    constexpr int CENTER_CHUNK = chunkCoordAt({0.f, 0.f}).x;

    utils::Vector2f planet_center = WORLD_CENTER;
    float planet_radius = TILE_DIM * 300;

    for (int ix = -CHUNK_COUNT / 2; ix <= CHUNK_COUNT / 2; ++ix)
    {
        for (int iy = -CHUNK_COUNT / 2; iy <= CHUNK_COUNT / 2; ++iy)
        {
            MapChunk chunk;
            ChunkInfo info;
            ChunkCoord coords = {ix + CENTER_CHUNK, iy + CENTER_CHUNK};
            chunk = generateCave(coords, planet_center, planet_radius, 0.4f).first;

            saveChunk(chunk, coords);
        }
    }
}

void smoothWorld()
{
    for (ChunkId chunk_id = 0; chunk_id < g_map.chunks.size(); ++chunk_id)
    {
        MapChunk &chunk = g_map.chunks.at(chunk_id);
        ChunkCoord chunk_coords = g_map.chunks_info.at(chunk_id).coords;
        for (int yi = 0; yi < CHUNK_SIZE; ++yi)
        {
            for (int xi = 0; xi < CHUNK_SIZE; ++xi)
            {
                TileCoord center_pos = {chunk_coords.x * CHUNK_SIZE + xi, chunk_coords.y * CHUNK_SIZE + yi};
                TileCoord left_pos = {center_pos.x - 1, center_pos.y};
                TileCoord right_pos = {center_pos.x + 1, center_pos.y};
                TileCoord down_pos = {center_pos.x, center_pos.y - 1};
                TileCoord up_pos = {center_pos.x, center_pos.y + 1};

                if (center_pos.x == g_map.lower_left_coord.x * CHUNK_SIZE ||
                    center_pos.y == g_map.lower_left_coord.y * CHUNK_SIZE ||
                    center_pos.x == (g_map.lower_left_coord.x + CHUNKS_IN_MAP_COUNT) * CHUNK_SIZE - 1 ||
                    center_pos.y == (g_map.lower_left_coord.y + CHUNKS_IN_MAP_COUNT) * CHUNK_SIZE - 1)
                {
                    continue;
                }

                Tile &c = g_map.tileAt(center_pos);
                Tile &l = g_map.tileAt(left_pos);
                Tile &r = g_map.tileAt(right_pos);
                Tile &d = g_map.tileAt(down_pos);
                Tile &u = g_map.tileAt(up_pos);
                if (c.type == TileType::None && c.dir == TileDir::Center)
                {
                    if (u.type == TileType::None &&
                        r.type == TileType::None &&
                        d.type == TileType::Rock && d.dir == TileDir::Center &&
                        l.type == TileType::Rock && l.dir == TileDir::Center)
                    {
                        c.dir = TileDir::UpRight;
                        c.type = TileType::Rock;
                    }
                }
            }
        }
    }
}

static void collideWithChunk(MapChunk &chunk,
                             utils::Vector2f chunk_lower_left,
                             utils::Vector2f &pos,
                             utils::Vector2f &vel,
                             utils::Vector2f size,
                             std::function<void(Tile&)> on_collision
                            )
{
    Rectf collider = {pos.x - size.x / 2.f, pos.y - size.y / 2.f, size.x, size.y};
    for (int yi = 0; yi < CHUNK_SIZE; ++yi)
    {
        for (int xi = 0; xi < CHUNK_SIZE; ++xi)
        {
            Tile& tile = chunk.tiles.at(yi * CHUNK_SIZE + xi);
            if (tile.type == TileType::None)
            {
                continue;
            }

            Vec2 tile_center = chunk_lower_left + Vec2{(xi + 0.5f) * TILE_DIM,
                                                       (yi + 0.5f) * TILE_DIM};

            Rectf tile_bounds = {tile_center.x - TILE_DIM / 2.f,
                                 tile_center.y - TILE_DIM / 2.f,
                                 TILE_DIM,
                                 TILE_DIM};
            if (!tile_bounds.intersects(collider))
            {
                continue;
            }

            float dx = tile_center.x - pos.x;
            float overlap_x = (TILE_DIM + size.x) * 0.5f - std::abs(dx);

            float dy = tile_center.y - pos.y;
            float overlap_y = (TILE_DIM + size.y) * 0.5f - std::abs(dy);

            if (overlap_x <= 0 || overlap_y <= 0)
            {
                continue;
            }

            if (overlap_x < overlap_y)
            {
                pos.x += 0.1*(dx > 0 ? -overlap_x : overlap_x);
                if (vel.x * dx > 0.f)
                {
                    vel.x = 0;
                }
            }
            else
            {
                pos.y += 0.1*(dy > 0 ? -overlap_y : overlap_y);
                if (vel.y * dy > 0.f)
                {
                    vel.y = 0;
                }
            }
            on_collision(tile);
        }
    }
}
void collideWithMap(Map &map,
                    utils::Vector2f &pos,
                    utils::Vector2f &vel,
                    utils::Vector2f size,
                    std::function<void(Tile &)> on_collision)
{
    Vec2 ll = pos - size / 2.f;
    Vec2 ur = pos + size / 2.f;

    ChunkCoord min_coord = chunkCoordAt(ll);
    ChunkCoord max_coord = chunkCoordAt(ur);

    for (int iy = min_coord.y; iy <= max_coord.y; ++iy)
    {
        for (int ix = min_coord.x; ix <= max_coord.x; ++ix)
        {
            ChunkId chunk_id = getChunk(ChunkCoord{ix, iy});
            if (chunk_id != NULL_CHUNK_ID)
            {
                collideWithChunk(g_map.chunks.at(chunk_id),
                                 g_map.chunks_info.at(chunk_id).lowerLeft(),
                                 pos,
                                 vel,
                                 size,
                                 on_collision);
            }
        }
    }
    assert(!std::isnan(vel.x));
}

static void generatePlanet(Vec2 planet_center, float planet_radius)
{

    uint32_t dx = std::floor(planet_radius / TILE_DIM);
    TileCoord planet_center_tile_coord = tileCoordAt(planet_center - WORLD_CENTER);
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