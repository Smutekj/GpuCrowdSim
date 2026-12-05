#ifndef RAY_CAST_H
#define RAY_CAST_H

#include "mapTiles.glsl"
#line 6 21

struct RayCast
{
    vec2 hit_point;
    ivec2 hit_coord;
    uint hit_tile_id;
    float ray_length;
};

float cross2D(vec2 a, vec2 b)
{
    return a.x * b.y - a.y * b.x; 
}

RayCast rayCast(vec2 start, vec2 dir, float max_distance)
{
    RayCast result;
    result.hit_point = start + dir * max_distance;
    result.ray_length = max_distance;
    result.hit_tile_id = 0u;

    int dx = dir.x > 0.f ? 1 : -1;
    int dy = dir.y > 0.f ? 1 : -1;
    float dtile_x = dir.x > 0.f ? 1 : 0;
    float dtile_y = dir.y > 0.f ? 1 : 0;

    vec2 point = start;
    dir /= length(dir);

    ivec2 start_coord = tileCoordAt(start);
    int tile_x = start_coord.x;
    int tile_y = start_coord.y;
    Tile tile = mapTileAtCoord(start_coord);


    float gradient = dir.y / dir.x;
    float inv_gradient = dir.x / dir.y;
    vec2 pos = start;
    float ray_length = 0.f;
    while (ray_length < max_distance)
    {
        vec2 v_ur = u_tile_dim * vec2(float(tile_x) + dtile_x, float(tile_y) + dtile_y) - pos;
        
        bool is_transparent = (getType(tile) == TILE_TYPE_NONE ||
                                getType(tile) == TILE_TYPE_BUILDING ||
                                getDir(tile) != TILE_DIR_CENTER);
        if (!is_transparent)
        {
            result.hit_point = pos;
            result.ray_length = ray_length;
            result.hit_tile_id = getType(tile);
            result.hit_coord = ivec2(tile_x, tile_y);
            return result;
        }

        if ((float(dx * dy) * cross2D(v_ur, dir)) > 0.f)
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

        tile = mapTileAtCoord(ivec2(tile_x, tile_y));
        ray_length = length(pos - start);
    }
    result.ray_length = max_distance;
    result.hit_tile_id = 0;
    result.hit_point = pos;
    result.hit_coord = ivec2(tile_x, tile_y);

    return result;
}

RayCast lineOfSight(vec2 start, vec2 end)
{
    RayCast result;
    result.hit_tile_id = TILE_TYPE_NONE;

    vec2 dir = end - start;
    ivec2 start_grid_coords = tileCoordAt(start);
    ivec2 end_grid_coords = tileCoordAt(end);
    
    if(start_grid_coords == end_grid_coords)
    {
        return result;
    }
    if(!isNavigable(mapTileAtCoord(end_grid_coords)))
    {
        result.hit_tile_id = TILE_TYPE_ROCK;
        return result;
    }

    int dx = dir.x > 0. ? 1 : -1;
    int dy = dir.y > 0. ? 1 : -1;
    
    ivec2 tile_coords = start_grid_coords;
    
    uint steps_count =  uint(abs(start_grid_coords.x - end_grid_coords.x) +
                             abs(start_grid_coords.y - end_grid_coords.y));
    for(uint step_id = 1u; step_id < steps_count; ++step_id)
    {
        vec2 tile_center = (vec2(tile_coords) + vec2(0.5)) * u_tile_dim;
        float step_x = dir.y * (tile_center.x + 0.5 * float(dx) * u_tile_dim - start.x);
        float step_y = dir.x * (tile_center.y + 0.5 * float(dy) * u_tile_dim - start.y);

        if(abs(step_x) < abs(step_y))
        {
            tile_coords += ivec2(dx, 0);
        }
        else
        {
            tile_coords += ivec2(0, dy);
        }
        
        Tile tile = mapTileAtCoord(tile_coords);
        uint tile_type = getType(tile);
        if(!isNavigable(tile))
        {
            if(abs(step_x) < abs(step_y))
            {
                result.hit_point = vec2(tile_center.x + 0.5 * float(dx) * u_tile_dim, start.y + step_y / dir.x);
            }else{
                result.hit_point = vec2(start.x + step_x / dir.y, tile_center.y + 0.5 * float(dy) * u_tile_dim);
            }
            result.hit_coord = tile_coords;
            result.hit_tile_id = tile_type;
            return result; 
        }
    }
    
    result.hit_tile_id = TILE_TYPE_NONE;
    return result;
}

bool lineOfSight(ivec2 start_grid_coords, ivec2 end_grid_coords)
{
    if(start_grid_coords == end_grid_coords)
    {
        return true;
    }

    ivec2 dir = end_grid_coords - start_grid_coords;

    int dx = dir.x > 0 ? 1 : -1;
    int dy = dir.y > 0 ? 1 : -1;
    
    ivec2 delta_coords = ivec2(0);
    Tile tile = mapTileAtCoord(start_grid_coords);
    
    uint steps_count =  uint(abs(dir.x) + abs(dir.y));
    for(uint step_id = 1u; step_id < steps_count && isNavigable(tile); ++step_id)
    {
        int step_x = (2 * delta_coords.x + dx) * dir.y;
        int step_y = (2 * delta_coords.y + dy) * dir.x;

        if(abs(step_x) < abs(step_y))
        {
            // if(!canWalkBetween(tile_id, tile_id+dx))
            // {
            //     return false; 
            // }
            delta_coords.x += dx;
        }
        else if(abs(step_y) < abs(step_x))
        {
            // if(!canWalkBetween(tile_id, tile_id + dy * int(u_pathfinding_grid_size)))
            // {
            //    return false; 
            // }
            delta_coords.y += dy;
        }
        else if(abs(step_x) == abs(step_y))
        {
            //! corner crossing --> at least one cell needs to be open 
            // int tile_id1 = map;
            // int tile_id2 = tile_id + dy * int(u_pathfinding_grid_size);
            // if(!canWalkBetween(tile_id, tile_id1) && !canWalkBetween(tile_id, tile_id2))
            // {
            //     return false;
            // }

            delta_coords += ivec2(dx, dy);
            step_id += 1;
        }
        
        tile = mapTileAtCoord(start_grid_coords + delta_coords);
    }

    return isNavigable(tile);
}

#endif //RAY_CAST_H