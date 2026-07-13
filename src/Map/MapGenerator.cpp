#include "MapGenerator.h"

#include "Utils/RandomTools.h"
#include "Simplex.h"

struct osn_context *ctx = nullptr;

std::pair<MapChunk, ChunkInfo> generateCave(ChunkCoord coord, float cave_size)
{

    open_simplex_noise(utils::randi(10000), &ctx);

    MapChunk chunk;
    ChunkInfo info;
    info.coords = coord;
    for (int xi = 0; xi < CHUNK_SIZE; ++xi)
    {
        for (int yi = 0; yi < CHUNK_SIZE; ++yi)
        {
            float value = open_simplex_noise2(ctx, (double)xi * TILE_DIM / (cave_size), (double)yi * TILE_DIM / (cave_size));
            if (value > 0.15)
            {
                chunk.tiles.at(yi * CHUNK_SIZE + xi).type = TileType::Rock;
            }
        }
    }
    open_simplex_noise(utils::randi(10000), &ctx);
    for (int xi = 0; xi < CHUNK_SIZE; ++xi)
    {
        for (int yi = 0; yi < CHUNK_SIZE; ++yi)
        {
            int tile_id = yi * CHUNK_SIZE + xi;
            float value = open_simplex_noise2(ctx, (double)xi * TILE_DIM / (cave_size/4.f), (double)yi * TILE_DIM / (cave_size/4.f));
            if (value > 0.5 && chunk.tiles.at(tile_id).type != TileType::None)
            {
                chunk.tiles.at(yi * CHUNK_SIZE + xi).type = TileType::Gold;
            }
        }
    }
    open_simplex_noise(utils::randi(10000), &ctx);
    for (int xi = 0; xi < CHUNK_SIZE; ++xi)
    {
        for (int yi = 0; yi < CHUNK_SIZE; ++yi)
        {
            int tile_id = yi * CHUNK_SIZE + xi;
            float value = open_simplex_noise2(ctx, (double)xi * TILE_DIM / (cave_size/4.f), (double)yi * TILE_DIM / (cave_size/4.f));
            if (value > 0.3 && chunk.tiles.at(tile_id).type != TileType::None)
            {
                chunk.tiles.at(yi * CHUNK_SIZE + xi).type = TileType::Uranium;
            }
        }
    }
    return {chunk, info};
}

void generateWorld()
{

    constexpr int CHUNK_COUNT = 20;
    constexpr int CENTER_CHUNK = chunkCoordAt({0.f, 0.f}).x;

    for (int ix = -CHUNK_COUNT / 2; ix <= CHUNK_COUNT / 2; ++ix)
    {
        for (int iy = -CHUNK_COUNT / 2; iy <= CHUNK_COUNT / 2; ++iy)
        {
            MapChunk chunk;
            ChunkInfo info;
            ChunkCoord coords = {ix + CENTER_CHUNK, iy + CENTER_CHUNK};
            if (utils::randi(10) <= 5)
            {
                chunk = generateCave(coords, 0.4f).first;
            }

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

void generateHexWorld(float cave_size)
{
    open_simplex_noise(utils::randi(10000), &ctx);

    for (int xi = 0; xi < HEX_COUNT; ++xi)
    {
        for (int yi = 0; yi < HEX_COUNT; ++yi)
        {
            float value = open_simplex_noise2(ctx,
                                              (double)xi * TILE_DIM / (cave_size),
                                              (double)yi * TILE_DIM / (cave_size));
            if (value > 0.15)
            {
                g_hex_tiles.at(xi + yi * HEX_COUNT).type = TileType::Rock;
            }
        }
    }
}
using Vec2 = utils::Vector2f;

static void collideWithChunk(const MapChunk &chunk,
                             utils::Vector2f chunk_lower_left,
                             utils::Vector2f &pos,
                             utils::Vector2f &vel,
                             utils::Vector2f size)
{
    Rectf collider = {pos.x - size.x / 2.f, pos.y - size.y / 2.f, size.x, size.y};
    for (int yi = 0; yi < CHUNK_SIZE; ++yi)
    {
        for (int xi = 0; xi < CHUNK_SIZE; ++xi)
        {
            if (chunk.tiles.at(yi * CHUNK_SIZE + xi).type == TileType::None)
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
                pos.x += (dx > 0 ? -overlap_x : overlap_x);
                if (vel.x * dx > 0.f)
                {
                    vel.x = 0;
                }
            }
            else
            {
                pos.y += (dy > 0 ? -overlap_y : overlap_y);
                if (vel.y * dy > 0.f)
                {
                    vel.y = 0;
                }
            }
        }
    }
}
void collideWithMap(const Map &map, utils::Vector2f &pos, utils::Vector2f &vel, utils::Vector2f size)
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
                                 size);
            }
        }
    }
}

RayCastResultTile rayCastMap(const Map &map, utils::Vector2f start, utils::Vector2f dir, float max_distance)
{
    RayCastResultTile result;
    result.pos = start + dir * max_distance;
    result.distance = max_distance;

    int dx = 2 * (dir.x > 0.f) - 1;
    int dy = 2 * (dir.y > 0.f) - 1;
    int dtile_x = (dir.x > 0.f);
    int dtile_y = (dir.y > 0.f);

    if (!findChunkAt(start))
    {
        return result;
    }

    utils::Vector2f point = start;
    dir /= utils::norm(dir);

    int tile_x = tileCoordAt(start).x;
    int tile_y = tileCoordAt(start).y;
    TileType tile = g_map.tileAt({tile_x, tile_y}).type;

    Vec2 pos = start;
    float distance = 0.f;
    while (distance < max_distance &&
           tile == TileType::None)
    {
        Vec2 v_ur = TILE_DIM * Vec2{tile_x + dtile_x, tile_y + dtile_y} - pos - WORLD_CENTER;

        bool goes_up = (dx * dy) * utils::cross(v_ur, dir) > 0.f;
        if (goes_up)
        {
            pos.x += dir.x / dir.y * v_ur.y;
            pos.y += v_ur.y;
            tile_y += dy;
        }
        else
        {
            pos.x += v_ur.x;
            pos.y += dir.y / dir.x * v_ur.x;
            tile_x += dx;
        }

        tile = g_map.tileAt(TileCoord{tile_x, tile_y}).type;
        distance = utils::dist(pos, start);
    }
    result.distance = distance;
    result.tile = tile;
    result.pos = pos;
    result.coord = {tile_x, tile_y};

    return result;
}