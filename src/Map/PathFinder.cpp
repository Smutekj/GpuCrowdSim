#include "PathFinder.h"

#include <Renderer.h>
#include <Utils/Logging.h>

#include <vector>
#include <queue>

#include "Chunk.h"
#include "Assets.h"
#include "Utils/Time.h"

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

constexpr float SQRT2 = 1.4142135623730950488016887242097f;
constexpr int PATHFINDING_CHUNK_SIZE = 3 * CHUNK_SIZE;
std::array<TilePathPoint, PATHFINDING_CHUNK_SIZE * PATHFINDING_CHUNK_SIZE> g_tile_g_values;

double g_pathfinding_init_time = 0.f;

void initPathFindingWithSameTarget(Vec2 target_pos)
{
    auto tic = utils::timeNow();

    TileCoord end_tile = tileCoordAt(target_pos);
    TileCoord lower_left_tile = end_tile - TileCoord{PATHFINDING_CHUNK_SIZE / 2, PATHFINDING_CHUNK_SIZE / 2};
    auto tileId = [=](const TileCoord &coord)
    {
        auto dx = coord.x - lower_left_tile.x;
        auto dy = coord.y - lower_left_tile.y;
        return dx + dy * PATHFINDING_CHUNK_SIZE;
    };

    g_tile_g_values.fill(TilePathPoint{
        .coord = TileCoord{0, 0},
        .g_value = std::numeric_limits<float>::infinity()});
    g_tile_g_values.at(tileId(end_tile)).g_value = 0.f;

    //! create flow field

    std::array<utils::Vector2i, 8> offsets = {
        utils::Vector2i{0, -1},
        utils::Vector2i{-1, 0},
        utils::Vector2i{+1, 0},
        utils::Vector2i{0, +1},
    };
    std::array<utils::Vector2i, 8> diag_offsets = {
        utils::Vector2i{-1, -1},
        utils::Vector2i{+1, -1},
        utils::Vector2i{-1, +1},
        utils::Vector2i{+1, +1},
    };

    std::deque<QueueEntry> to_visit;
    to_visit.push_back(QueueEntry{
        end_tile,
        0,
        0,
    });
    while (!to_visit.empty())
    {
        auto [coord, g_value, f_value] = to_visit.front();
        to_visit.pop_front();

        for (auto [dx, dy] : offsets)
        {
            TileCoord neighbour_coord = TileCoord{coord.x + dx, coord.y + dy};
            //! limit search to the square
            if (neighbour_coord.x < lower_left_tile.x ||
                neighbour_coord.x >= lower_left_tile.x + PATHFINDING_CHUNK_SIZE ||
                neighbour_coord.y < lower_left_tile.y ||
                neighbour_coord.y >= lower_left_tile.y + PATHFINDING_CHUNK_SIZE)
            {
                continue;
            }
            if (g_map.tileAt(neighbour_coord).type != TileType::None)
            {
                continue;
            }

            int neighbour_id = tileId(neighbour_coord);
            Vec2 center = Vec2{(neighbour_coord.x + 0.5f) * TILE_DIM, (neighbour_coord.y + 0.5f) * TILE_DIM};
            float new_g_value = g_value + std::abs(dx + dy) * TILE_DIM;
            float new_f_value = new_g_value;
            TilePathPoint &neighbour_tile = g_tile_g_values.at(neighbour_id);
            if (new_g_value < neighbour_tile.g_value)
            {
                to_visit.push_back({.coord = neighbour_coord, .g_value = new_g_value, .f_value = new_f_value});
                neighbour_tile =
                    {
                        coord,
                        new_g_value,
                    };
            }
        }

        for (auto [dx, dy] : diag_offsets)
        {
            TileCoord neighbour_coord = TileCoord{coord.x + dx, coord.y + dy};
            //! limit search to the square
            if (neighbour_coord.x < lower_left_tile.x ||
                neighbour_coord.x >= lower_left_tile.x + PATHFINDING_CHUNK_SIZE ||
                neighbour_coord.y < lower_left_tile.y ||
                neighbour_coord.y >= lower_left_tile.y + PATHFINDING_CHUNK_SIZE)
            {
                continue;
            }

            TileCoord adj1_coord = TileCoord{coord.x, neighbour_coord.y};
            TileCoord adj2_coord = TileCoord{neighbour_coord.x, coord.y};
            TileType tile_center = g_map.tileAt(neighbour_coord).type;
            TileType tile_adj1 = g_map.tileAt(adj1_coord).type;
            TileType tile_adj2 = g_map.tileAt(adj2_coord).type;
            if (tile_center != TileType::None || tile_adj1 != TileType::None || tile_adj2 != TileType::None)
            {
                continue;
            }

            int neighbour_id = tileId(neighbour_coord);
            Vec2 center = Vec2{(neighbour_coord.x + 0.5f) * TILE_DIM, (neighbour_coord.y + 0.5f) * TILE_DIM};
            float new_g_value = g_value + SQRT2 * TILE_DIM;
            TilePathPoint &neighbour_tile = g_tile_g_values.at(neighbour_id);
            if (new_g_value < neighbour_tile.g_value)
            {
                to_visit.push_back({.coord = neighbour_coord, .g_value = new_g_value, .f_value = 0});
                neighbour_tile =
                    {
                        coord,
                        new_g_value,
                    };
            }
        }
    }

    g_pathfinding_init_time = utils::getDt(utils::timeNow(), tic);
}

std::deque<utils::Vector2f> findPath(utils::Vector2f start_pos, utils::Vector2f end_pos)
{
    std::deque<Vec2> path;

    //! find path from tiles
    TileCoord start_tile = tileCoordAt(start_pos);
    TileCoord end_tile = tileCoordAt(end_pos);
    TileCoord lower_left_tile = end_tile - TileCoord{PATHFINDING_CHUNK_SIZE / 2, PATHFINDING_CHUNK_SIZE / 2};
    auto tileId = [=](const TileCoord &coord)
    {
        auto dx = coord.x - lower_left_tile.x;
        auto dy = coord.y - lower_left_tile.y;
        return dx + dy * PATHFINDING_CHUNK_SIZE;
    };
    auto isOutisdeChunk = [=](const TileCoord &coord)
    {
        return coord.x < lower_left_tile.x ||
               coord.x >= lower_left_tile.x + PATHFINDING_CHUNK_SIZE ||
               coord.y < lower_left_tile.y ||
               coord.y >= lower_left_tile.y + PATHFINDING_CHUNK_SIZE;
    };

    if (isOutisdeChunk(start_tile))
    {
        return {start_pos};
    }
    if (g_tile_g_values.at(tileId(start_tile)).g_value == std::numeric_limits<float>::infinity())
    {
        return {start_pos};
    }

    //! smooth the path (we go from agents start towards its goal)
    Vec2 prev_path_point = end_pos;
    path.push_back(start_pos);
    TileCoord current = start_tile;
    while (current != end_tile)
    {
        TileCoord next = g_tile_g_values.at(tileId(current)).coord;

        Vec2 path_point = {
            (next.x + 0.5f) * TILE_DIM - WORLD_CENTER.x,
            (next.y + 0.5f) * TILE_DIM - WORLD_CENTER.y};

        RayCastResultDirect cast = rayCastDirect(g_map, path_point, path.front());
        if (!cast.reached_target)
        {
            path.push_back(prev_path_point);
            if (next == TileCoord{0, 0})
            {
                path.push_back(end_pos);
                return path;
            }
        }

        prev_path_point = path_point;
        if (current == next ||
            isOutisdeChunk(next))
        {
            break;
        }
        current = next;
    }
    path.push_back(end_pos);
    return path;
}

/// @brief does A* from \p start to \p end
/// @param start_pos 
/// @param end_pos 
/// @return 
std::deque<utils::Vector2f> findNewPath(utils::Vector2f start_pos, utils::Vector2f end_pos)
{
    std::deque<Vec2> path;

    //! find path from tiles
    TileCoord start_tile = tileCoordAt(start_pos);
    TileCoord end_tile = tileCoordAt(end_pos);
    TileCoord lower_left_tile = end_tile - TileCoord{PATHFINDING_CHUNK_SIZE / 2, PATHFINDING_CHUNK_SIZE / 2};
    auto tileId = [=](const TileCoord &coord)
    {
        auto dx = coord.x - lower_left_tile.x;
        auto dy = coord.y - lower_left_tile.y;
        return dx + dy * PATHFINDING_CHUNK_SIZE;
    };
    auto isOutisdeChunk = [=](const TileCoord &coord)
    {
        return coord.x < lower_left_tile.x ||
               coord.x >= lower_left_tile.x + PATHFINDING_CHUNK_SIZE ||
               coord.y < lower_left_tile.y ||
               coord.y >= lower_left_tile.y + PATHFINDING_CHUNK_SIZE;
    };

    std::array<TilePathPoint, PATHFINDING_CHUNK_SIZE * PATHFINDING_CHUNK_SIZE> tile_g_values;
    tile_g_values.fill(TilePathPoint{
        .coord = TileCoord{0, 0},
        .g_value = std::numeric_limits<float>::infinity(),
    });
    tile_g_values.at(tileId(end_tile)).g_value = 0.f;

    std::vector<QueueEntry>
        to_visit_storage;
    to_visit_storage.reserve(tile_g_values.size());
    auto min_distance_comparator = [](const QueueEntry &p1, const QueueEntry &p2)
    {
        return p1.f_value > p2.f_value;
    };
    std::priority_queue to_visit{to_visit_storage.begin(), to_visit_storage.end(), min_distance_comparator};

    std::array<utils::Vector2i, 8> offsets = {
        utils::Vector2i{0, -1},
        utils::Vector2i{-1, 0},
        utils::Vector2i{+1, 0},
        utils::Vector2i{0, +1},
    };
    std::array<utils::Vector2i, 8> diag_offsets = {
        utils::Vector2i{-1, -1},
        utils::Vector2i{+1, -1},
        utils::Vector2i{-1, +1},
        utils::Vector2i{+1, +1},
    };

    to_visit.push(
        QueueEntry{
            end_tile,
            0,
            0,
        });
    bool end_found = false;
    while (!to_visit.empty())
    {
        auto [coord, g_value, f_value] = to_visit.top();
        to_visit.pop();

        if (coord == start_tile)
        {
            end_found = true;
            break;
        }

        for (auto [dx, dy] : offsets)
        {
            TileCoord neighbour_coord = TileCoord{coord.x + dx, coord.y + dy};
            //! limit search to the square
            if (neighbour_coord.x < lower_left_tile.x ||
                neighbour_coord.x >= lower_left_tile.x + PATHFINDING_CHUNK_SIZE ||
                neighbour_coord.y < lower_left_tile.y ||
                neighbour_coord.y >= lower_left_tile.y + PATHFINDING_CHUNK_SIZE)
            {
                continue;
            }
            if (g_map.tileAt(neighbour_coord).type != TileType::None)
            {
                continue;
            }

            int neighbour_id = tileId(neighbour_coord);
            Vec2 center = Vec2{(neighbour_coord.x + 0.5f) * TILE_DIM, (neighbour_coord.y + 0.5f) * TILE_DIM};
            float new_g_value = g_value + std::abs(dx + dy) * TILE_DIM;
            float new_f_value = new_g_value + utils::norm(center - start_pos);
            auto &neighbour_tile = tile_g_values.at(neighbour_id);
            if (new_g_value < neighbour_tile.g_value)
            {
                to_visit.push({.coord = neighbour_coord, .g_value = new_g_value, .f_value = new_f_value});
                neighbour_tile =
                    {
                        coord,
                        new_g_value,
                    };
            }
        }

        for (auto [dx, dy] : diag_offsets)
        {
            TileCoord neighbour_coord = TileCoord{coord.x + dx, coord.y + dy};
            //! limit search to the square
            if (neighbour_coord.x < lower_left_tile.x ||
                neighbour_coord.x >= lower_left_tile.x + PATHFINDING_CHUNK_SIZE ||
                neighbour_coord.y < lower_left_tile.y ||
                neighbour_coord.y >= lower_left_tile.y + PATHFINDING_CHUNK_SIZE)
            {
                continue;
            }

            TileCoord adj1_coord = TileCoord{coord.x, neighbour_coord.y};
            TileCoord adj2_coord = TileCoord{neighbour_coord.x, coord.y};
            TileType tile_center = g_map.tileAt(neighbour_coord).type;
            TileType tile_adj1 = g_map.tileAt(adj1_coord).type;
            TileType tile_adj2 = g_map.tileAt(adj2_coord).type;
            if (tile_center != TileType::None || tile_adj1 != TileType::None || tile_adj2 != TileType::None)
            {
                continue;
            }

            int neighbour_id = tileId(neighbour_coord);
            Vec2 center = Vec2{(neighbour_coord.x + 0.5f) * TILE_DIM, (neighbour_coord.y + 0.5f) * TILE_DIM};
            float new_g_value = g_value + SQRT2 * TILE_DIM;
            float new_f_value = new_g_value + utils::norm(center - start_pos);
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
        return {start_pos};
    }

    //! smooth the path (we go from agents start towards its goal)
    Vec2 prev_path_point = end_pos;
    path.push_back(start_pos);
    TileCoord current = start_tile;
    while (current != end_tile)
    {
        TileCoord next = tile_g_values.at(tileId(current)).coord;

        Vec2 path_point = {
            (next.x + 0.5f) * TILE_DIM - WORLD_CENTER.x,
            (next.y + 0.5f) * TILE_DIM - WORLD_CENTER.y};

        RayCastResultDirect cast = rayCastDirect(g_map, path_point, path.front());
        if (!cast.reached_target)
        {
            path.push_back(prev_path_point);
        }

        prev_path_point = path_point;
        current = next;
    }
    path.push_back(end_pos);
    return path;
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

    if (!findChunkAt(start))
    {
        return result;
    }

    float max_distance = utils::norm(dir);
    dir /= max_distance;
    utils::Vector2f point = start;

    int tile_x = tileCoordAt(start).x;
    int tile_y = tileCoordAt(start).y;
    TileType tile = g_map.tileAt({tile_x, tile_y}).type;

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
                Vec2 target_tile_pos = Vec2{g_tile_g_values.at(i).coord} * TILE_DIM + Vec2{TILE_DIM / 2.f};

                Vec2 dir = target_tile_pos - tile_pos;
                dir /= utils::norm(dir);
                dir *= TILE_DIM * 0.8;
                canvas.drawLineBatched(tile_pos - WORLD_CENTER, tile_pos + dir - WORLD_CENTER, TILE_DIM / 10.f, Color{0, 1, 1, 0.8});
            }
        }
    }
}


using Vec2i = utils::Vector2i;
bool lineOfSight(Vec2i start_grid_coords, Vec2i end_grid_coords)
{
    if(start_grid_coords == end_grid_coords)
    {
        return true;
    }

    Vec2i dir = end_grid_coords - start_grid_coords;

    int dx = dir.x > 0 ? 1 : -1;
    int dy = dir.y > 0 ? 1 : -1;
    
    Vec2i delta_coords = {0};
    Vec2i tile_coords = start_grid_coords;
    
    uint steps_count =  uint(abs(dir.x) + abs(dir.y));
    for(uint step_id = 1u; step_id < steps_count; ++step_id)
    {
        int step_x = (2 * delta_coords.x + dx) * dir.y;
        int step_y = (2 * delta_coords.y + dy) * dir.x;

        if(abs(step_x) < abs(step_y))
        {
            delta_coords.x += dx;
            tile_coords += Vec2i{dx, 0};
        }
        else if(abs(step_y) < abs(step_x))
        {
            delta_coords.y += dy;
            tile_coords += Vec2i{0, dy};
        }
        else if(abs(step_x) == abs(step_y))
        {
            //! corner crossing --> at least one cell needs to be open 
            int tile_id_1 = tile_id + dx;
            int tile_id_2 = tile_id + dy * int(u_pathfinding_grid_size);
            tile_coords1 += Vec2i{dx, 0};
            tile_coords2 += Vec2i{0, dy};
            Tile tile1 = g_map.tileAt(tile_coords1);
            Tile tile2 = g_map.tileAt(tile_coords2);
            if(tile1.type != TileType::None && tile2.type != TileType::None)
            {
                return false;
            }

            delta_coords += Vec2i{dx, dy};
            tile_coords += Vec2i{dx, dy};
            step_id += 1;
        }
        
        Tile tile = g_map.tileAt(tile_coords);
        if(tile.type != TileType::None)
        {
            return false; 
        }
    }

    return true;
}



