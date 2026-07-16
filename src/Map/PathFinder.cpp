#include "PathFinder.h"

#include <vector>
#include <queue>

#include "Chunk.h"

using Vec2 = utils::Vector2f;

std::deque<utils::Vector2f> findPath(utils::Vector2f start_pos, utils::Vector2f end_pos)
{
    struct TilePathPoint
    {
        TileCoord coord;
        float g_value = std::numeric_limits<float>::infinity();
    };
    struct QueueEntry
    {
        TileCoord coord;
        float g_value = std::numeric_limits<float>::infinity();
        float f_value = std::numeric_limits<float>::infinity();
    };

    std::deque<Vec2> path;

    //! find path from tiles
    int path_chunk_size = 2 * CHUNK_SIZE;
    int tiles_count = path_chunk_size * path_chunk_size;
    std::vector<TilePathPoint> tile_g_values(tiles_count,
                                             TilePathPoint{
                                                 .coord = TileCoord{0, 0},
                                                 .g_value = std::numeric_limits<float>::infinity()});
    TileCoord start_tile = tileCoordAt(start_pos);
    TileCoord end_tile = tileCoordAt(end_pos);
    TileCoord lower_left_tile = start_tile - TileCoord{path_chunk_size / 2, path_chunk_size / 2};
    auto tileId = [=](const TileCoord &coord)
    {
        auto dx = coord.x - lower_left_tile.x;
        auto dy = coord.y - lower_left_tile.y;
        return dx + dy * path_chunk_size;
    };
    tile_g_values.at(tileId(start_tile)).g_value = 0.f;

    std::vector<QueueEntry> to_visit_storage;
    to_visit_storage.reserve(tiles_count);
    auto min_distance_comparator = [](const QueueEntry &p1, const QueueEntry &p2)
    {
        return p1.f_value > p2.f_value;
    };
    std::priority_queue to_visit{to_visit_storage.begin(), to_visit_storage.end(), min_distance_comparator};

    std::array<utils::Vector2i, 8> offsets = {
        utils::Vector2i{-1, -1},
        utils::Vector2i{0, -1},
        utils::Vector2i{+1, -1},

        utils::Vector2i{-1, 0},
        utils::Vector2i{+1, 0},

        utils::Vector2i{-1, +1},
        utils::Vector2i{0, +1},
        utils::Vector2i{+1, +1},
    };

    to_visit.push(
        QueueEntry{
            start_tile,
            0,
            0,
        });
    bool end_found = false;
    while (!to_visit.empty())
    {
        auto [coord, g_value, f_value] = to_visit.top();
        to_visit.pop();

        if (coord == end_tile)
        {
            end_found = true;
            break;
        }

        for (auto [dx, dy] : offsets)
        {
            TileCoord neighbour_coord = TileCoord{coord.x + dx, coord.y + dy};
            //! limit search to the square
            if (neighbour_coord.x < lower_left_tile.x ||
                neighbour_coord.x >= lower_left_tile.x + path_chunk_size ||
                neighbour_coord.y < lower_left_tile.y ||
                neighbour_coord.y >= lower_left_tile.y + path_chunk_size)
            {
                continue;
            }
            if (g_map.tileAt(neighbour_coord).type != TileType::None)
            {
                continue;
            }

            int neighbour_id = tileId(neighbour_coord);
            Vec2 center = Vec2{(neighbour_coord.x + 0.5f) * TILE_DIM, (neighbour_coord.y + 0.5f) * TILE_DIM};
            float new_g_value = g_value + std::sqrt(dx * dx + dy * dy);
            float new_f_value = new_g_value + utils::norm(center - end_pos);
            if (new_g_value < tile_g_values.at(neighbour_id).g_value)
            {
                to_visit.push({.coord = neighbour_coord, .g_value = new_g_value, .f_value = new_f_value});
                tile_g_values.at(tileId(neighbour_coord)) = {
                    coord,
                    new_g_value};
            }
        }
    }

    if (!end_found)
    {
        return {start_pos, end_pos};
    }
    TileCoord current = end_tile;

    //! smooth the path
    Vec2 prev_path_point = end_pos;
    path.push_front(end_pos);
    while (current != start_tile)
    {
        TileCoord next = tile_g_values.at(tileId(current)).coord;

        Vec2 path_point = {
            (next.x + 0.5f) * TILE_DIM - WORLD_CENTER.x,
            (next.y + 0.5f) * TILE_DIM - WORLD_CENTER.y};

        RayCastResultDirect cast = rayCastDirect(g_map, path_point, path.front());
        if (!cast.reached_target)
        {
            path.push_front(prev_path_point);
        }

        prev_path_point = path_point;
        current = next;
    }
    path.push_front(start_pos);
    return path;
}

RayCastResultDirect rayCastDirect(const Map &map, utils::Vector2f start, utils::Vector2f target)
{
    RayCastResultDirect result;
    result.hit_point = target;

    utils::Vector2f dir = target - start;
    float max_distance = utils::norm(dir);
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
    while (distance < max_distance)
    {
        if (tile != TileType::None)
        {
            result.reached_target = false;
            result.hit_point = pos;
            result.distance = distance;
            return result;
        }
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
    result.distance = max_distance;
    result.hit_point = target;
    result.reached_target = true;
    return result;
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

    float gradient = dir.y / dir.x;
    float inv_gradient = dir.x / dir.y;
    Vec2 pos = start;
    float distance = 0.f;
    while (distance < max_distance &&
           tile == TileType::None)
    {
        Vec2 v_ur = TILE_DIM * Vec2{tile_x + dtile_x, tile_y + dtile_y} - pos - WORLD_CENTER;

        bool goes_up = (dx * dy) * utils::cross(v_ur, dir) > 0.f;
        if (goes_up)
        {
            pos.x += inv_gradient * v_ur.y;
            pos.y += v_ur.y;
            tile_y += dy;
        }
        else
        {
            pos.x += v_ur.x;
            pos.y += gradient * v_ur.x;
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