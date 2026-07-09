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
            float value = open_simplex_noise2(ctx, (double)xi * TILE_DIM / (cave_size), (double)yi * TILE_DIM / (cave_size));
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
using Vec2 = utils::Vector2f;

static void collideWithChunk(const MapChunk &chunk,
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

            Vec2 tile_center = chunk.lowerLeft() + Vec2{(xi + 0.5f) * TILE_DIM,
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
            MapChunk *p_chunk = getChunk(ChunkCoord{ix, iy});
            if (p_chunk)
            {
                collideWithChunk(*p_chunk, pos, vel, size);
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