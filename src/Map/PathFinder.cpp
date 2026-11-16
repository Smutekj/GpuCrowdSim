#include "PathFinder.h"

#include <Renderer.h>
#include <Utils/Logging.h>

#include <vector>
#include <execution>
#include <queue>

#include "Utils/Statistics.h"
#include "Chunk.h"
#include "Assets.h"
#include "Utils/Time.h"
#include "Agent.h"

struct TilePathPoint
{
    uint32_t blocked;
    uint32_t parent_id;
    float g_value = std::numeric_limits<float>::infinity();
};
struct QueueEntry
{
    uint32_t tile_id;
    float g_value = std::numeric_limits<float>::infinity();
    float f_value = std::numeric_limits<float>::infinity();
};

constexpr float SQRT2 = 1.4142135623730950488016887242097f;
constexpr int PATHFINDING_CHUNK_SIZE = CHUNKS_IN_MAP_COUNT * CHUNK_SIZE;
std::array<TilePathPoint, PATHFINDING_CHUNK_SIZE * PATHFINDING_CHUNK_SIZE> g_tile_g_values;

double g_pathfinding_init_time = 0.f;

static bool lineOfSight(Vec2i start_grid_coords, Vec2i end_grid_coords, const Map &map);

void resetPathfinding()
{
    TilePathPoint base_value = {.blocked = 0, .g_value = std::numeric_limits<float>::infinity()};
    std::fill( std::execution::par_unseq, begin(g_tile_g_values), end(g_tile_g_values), base_value);
}

static float manhattanDistance(const TileCoord &coord1, const TileCoord &coord2)
{
    return (float)(std::abs((int)coord1.x - (int)coord2.x) + std::abs((int)coord1.y - (int)coord2.y));
}

/// @brief does A* from \p start to \p end
/// @param start_pos
/// @param end_pos
/// @return
std::deque<utils::Vector2f> findNewPath(utils::Vector2f start_pos, utils::Vector2f end_pos)
{
    std::deque<Vec2> path;

    //! find path from tiles
    TileCoord start_tile_coords = tileCoordAt(start_pos);
    TileCoord end_tile_coords = tileCoordAt(end_pos);

    if (!g_map.isInside(start_tile_coords) || !g_map.isInside(end_tile_coords))
    {
        return {start_pos, end_pos};
    }

    if (g_map[start_tile_coords].type != TileType::None || g_map[end_tile_coords].type != TileType::None)
    {
        return {start_pos, end_pos} ;
    }

    uint32_t start_tile_id = g_map.tileId(start_tile_coords);
    uint32_t end_tile_id = g_map.tileId(end_tile_coords);

    TilePathPoint cell = TilePathPoint{.blocked = 0, .g_value = std::numeric_limits<float>::infinity()};
    g_tile_g_values.at(end_tile_id).g_value = 0.f;
    g_tile_g_values.at(end_tile_id).parent_id = end_tile_id;

    std::vector<QueueEntry> to_visit_storage;
    to_visit_storage.reserve(g_tile_g_values.size());
    auto min_distance_comparator = [](const QueueEntry &p1, const QueueEntry &p2)
    { return p1.f_value > p2.f_value; };
    std::priority_queue to_visit{to_visit_storage.begin(), to_visit_storage.end(), min_distance_comparator};

    std::array<utils::Vector2i, 4> offsets = {
        utils::Vector2i{0, -1},
        utils::Vector2i{-1, 0},
        utils::Vector2i{+1, 0},
        utils::Vector2i{0, +1},
    };

    to_visit.push(QueueEntry{end_tile_id, 0.f, 0.f});
    bool end_found = false;
    while (!to_visit.empty())
    {
        auto [tile_id, g_value, f_value] = to_visit.top();
        to_visit.pop();

        if (g_value > g_tile_g_values[tile_id].g_value)
        {
            // better one has already been opened
            continue;
        }

        if (tile_id == start_tile_id)
        {
            end_found = true;
            break;
        }

        uint32_t parent_id = g_tile_g_values[tile_id].parent_id;
        for (auto [dx, dy] : offsets)
        {
            TileCoord coord = g_map.tileCoord(tile_id);
            TileCoord neighbour_coord = TileCoord{coord.x + dx, coord.y + dy};
            //! limit search to the square
            if (!g_map.isInside(neighbour_coord))
            {
                continue;
            }
            if (g_map[neighbour_coord].type != TileType::None && g_map[neighbour_coord].type != TileType::Building)
            {
                continue;
            }

            uint32_t neighbour_id = g_map.tileId(neighbour_coord);
            TilePathPoint &neighbour_tile = g_tile_g_values[neighbour_id];
            TileCoord parent_coord = g_map.tileCoord(parent_id);

            uint32_t new_parent_id = tile_id;
            float new_g_value = g_value + std::abs(dx + dy) * TILE_DIM;
            float shortcut_g_value = g_tile_g_values[parent_id].g_value +
                                     utils::dist(Vec2{parent_coord} * TILE_DIM, Vec2{neighbour_coord} * TILE_DIM);
            float current_best_g_value = neighbour_tile.g_value;
            if (shortcut_g_value < std::min(current_best_g_value, new_g_value))
            {
                if (lineOfSight(neighbour_coord, parent_coord, g_map))
                {
                    //! we can see our parent -> we use it's g_value
                    new_g_value = shortcut_g_value;
                    new_parent_id = parent_id;
                }
            }
            if (new_g_value < neighbour_tile.g_value)
            {
                Vec2 center = Vec2{(neighbour_coord.x + 0.5f) * TILE_DIM, (neighbour_coord.y + 0.5f) * TILE_DIM};
                float new_f_value = new_g_value + utils::norm(center - start_pos);
                to_visit.push({.tile_id = neighbour_id, .g_value = new_g_value, .f_value = new_f_value});

                g_tile_g_values[neighbour_id].parent_id = new_parent_id;
                g_tile_g_values[neighbour_id].g_value = new_g_value;
            }
        }
    }

    if (!end_found)
    {
        return {start_pos};
    }

    //! smooth the path (we go from agents start towards its goal)
    Vec2 prev_path_point = end_pos;
    path.push_back(start_pos);
    uint32_t current_id = start_tile_id;
    while (current_id != end_tile_id)
    {
        uint32_t next_id = g_tile_g_values.at(current_id).parent_id;

        TileCoord next = g_map.tileCoord(next_id);
        Vec2 path_point = {
            (next.x + 0.5f) * TILE_DIM,
            (next.y + 0.5f) * TILE_DIM};
        path.push_back(path_point);
        prev_path_point = path_point;
        current_id = next_id;
    }
    path.push_back(end_pos);
    
    return path;
}

std::deque<utils::Vector2f> resetAndFindNewPath(utils::Vector2f start_pos, utils::Vector2f end_pos)
{
    resetPathfinding();
    return findNewPath(start_pos, end_pos);
}

RayCastResultDirect rayCastDirect(const Map &map, utils::Vector2f start, utils::Vector2f target)
{
    RayCastResultDirect result;
    result.hit_point = target;

    utils::Vector2f dir = target - start;
    int dx = 2 * (dir.x > 0.f) - 1;
    int dy = 2 * (dir.y > 0.f) - 1;
    int dtile_x = (dir.x > 0.f);
    int dtile_y = (dir.y > 0.f);

    int tile_x = tileCoordAt(start).x;
    int tile_y = tileCoordAt(start).y;
    TileType tile = g_map.tileAt({tile_x, tile_y}).type;
    if (!map.isInside({tile_x, tile_y}))
    {
        return result;
    }

    float max_distance = utils::norm(dir);
    dir /= max_distance;
    utils::Vector2f point = start;

    Vec2 pos = start;
    float distance = 0.f;
    while (distance < max_distance)
    {
        if (tile != TileType::None && tile != TileType::Building)
        {
            result.reached_target = false;
            result.hit_point = pos;
            result.distance = distance;
            result.tile = tile;
            return result;
        }
        Vec2 v_ur = TILE_DIM * Vec2{tile_x + dtile_x, tile_y + dtile_y} - pos;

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
    result.tile = tile;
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

    int tile_x = tileCoordAt(start).x;
    int tile_y = tileCoordAt(start).y;
    TileType tile = g_map.tileAt({tile_x, tile_y}).type;

    if (map.isInside({tile_x, tile_y}))
    {
        return result;
    }

    utils::Vector2f point = start;
    dir /= utils::norm(dir);


    float gradient = dir.y / dir.x;
    float inv_gradient = dir.x / dir.y;
    Vec2 pos = start;
    float distance = 0.f;
    while (distance < max_distance &&
           tile == TileType::None)
    {
        Vec2 v_ur = TILE_DIM * Vec2{tile_x + dtile_x, tile_y + dtile_y} - pos;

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

void drawPathfinder(Vec2 target_pos, Renderer &canvas, Assets &assets)
{
    //! find path from tiles
    TileCoord end_tile = tileCoordAt(target_pos);
    TileCoord lower_left_tile = end_tile - TileCoord{PATHFINDING_CHUNK_SIZE / 2, PATHFINDING_CHUNK_SIZE / 2};
    auto tileId = [=](const TileCoord &coord)
    {
        auto dx = coord.x - lower_left_tile.x;
        auto dy = coord.y - lower_left_tile.y;
        return dx + dy * PATHFINDING_CHUNK_SIZE;
    };

    for (size_t iy = 0; iy < PATHFINDING_CHUNK_SIZE; ++iy)
    {
        for (size_t ix = 0; ix < PATHFINDING_CHUNK_SIZE; ++ix)
        {
            size_t i = ix + iy * PATHFINDING_CHUNK_SIZE;

            TileCoord coord = {ix + lower_left_tile.x, iy + lower_left_tile.y};
            Vec2 tile_pos = Vec2{coord} * TILE_DIM + Vec2{TILE_DIM / 2.f};

            if (g_tile_g_values.at(i).g_value != std::numeric_limits<float>::infinity())
            {
                // Vec2 target_tile_pos = Vec2{g_tile_g_values.at(i).} * TILE_DIM + Vec2{TILE_DIM / 2.f};

                // Vec2 dir = target_tile_pos - tile_pos;
                // dir /= utils::norm(dir);
                // dir *= TILE_DIM * 0.8;
                // canvas.drawLineBatched(tile_pos, tile_pos + dir, TILE_DIM / 10.f, Color{0, 1, 1, 0.8});
            }
        }
    }
}

using Vec2i = utils::Vector2i;
bool lineOfSight(Vec2i start_grid_coords, Vec2i end_grid_coords, const Map &map)
{
    if (start_grid_coords == end_grid_coords)
    {
        return true;
    }

    Vec2i dir = end_grid_coords - start_grid_coords;

    int dx = dir.x > 0 ? 1 : -1;
    int dy = dir.y > 0 ? 1 : -1;

    Vec2i delta_coords = {0};
    Vec2i tile_coords = start_grid_coords;

    uint steps_count = uint(abs(dir.x) + abs(dir.y));
    for (uint step_id = 1u; step_id < steps_count; ++step_id)
    {
        int step_x = (2 * (tile_coords.x - start_grid_coords.x) + dx) * dir.y;
        int step_y = (2 * (tile_coords.y - start_grid_coords.y) + dy) * dir.x;

        if (abs(step_x) < abs(step_y))
        {
            tile_coords.x += dx;
        }
        else if (abs(step_y) < abs(step_x))
        {
            tile_coords.y += dy;
        }
        else
        {
            //! corner crossing --> at least one cell needs to be open
            Vec2i tile_coords1 = tile_coords + Vec2i{dx, 0};
            Vec2i tile_coords2 = tile_coords + Vec2i{0, dy};
            const Tile &tile1 = map[tile_coords1];
            const Tile &tile2 = map[tile_coords2];
            if (tile1.type != TileType::None && tile2.type != TileType::None)
            {
                return false;
            }

            tile_coords += Vec2i{dx, dy};
            step_id += 1;
        }

        if (map[tile_coords].type != TileType::None)
        {
            return false;
        }
    }

    return true;
}

RayCastResultDirect lineOfSight(Vec2 start, Vec2 end)
{
    RayCastResultDirect result;
    result.tile = TileType::None;

    Vec2 dir = end - start;
    Vec2i start_grid_coords = Vec2{tileCoordAt(start)};
    Vec2i end_grid_coords = Vec2{tileCoordAt(end)};

    if (start_grid_coords == end_grid_coords)
    {
        return result;
    }

    int dx = dir.x > 0.f ? 1 : -1;
    int dy = dir.y > 0.f ? 1 : -1;

    Vec2i tile_coords = start_grid_coords;

    uint32_t steps_count = std::abs(start_grid_coords.x - end_grid_coords.x) +
                           std::abs(start_grid_coords.y - end_grid_coords.y);
    for (uint32_t step_id = 1u; step_id < steps_count; ++step_id)
    {
        Vec2 tile_center = (Vec2{tile_coords} + Vec2{0.5f}) * TILE_DIM;
        float step_x = dir.y * (tile_center.x + 0.5f * dx * TILE_DIM - start.x);
        float step_y = dir.x * (tile_center.y + 0.5f * dy * TILE_DIM - start.y);

        if (std::abs(step_x) < std::abs(step_y))
        {
            tile_coords += Vec2i{dx, 0};
        }
        else
        {
            tile_coords += Vec2i{0, dy};
        }
        Tile tile = g_map.tileAt(TileCoord{tile_coords});
        if(!g_map.contains(TileCoord{tile_coords}))
        {
            result.reached_target = false;
            result.tile = tile.type;
            return result;
        }

        if (tile.type != TileType::None)
        {
            if (std::abs(step_x) < std::abs(step_y))
            {
                result.hit_point = Vec2{tile_center.x + 0.5f * dx * TILE_DIM, start.y + step_y / dir.x};
            }
            else
            {
                result.hit_point = Vec2{start.x + step_x / dir.y, tile_center.y + 0.5f * dy * TILE_DIM};
            }
            result.reached_target = false;
            result.tile = tile.type;
            return result;
        }
    }

    result.reached_target =true;
    result.tile = TileType::None;
    return result;
}