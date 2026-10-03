#ifndef RAY_CAST_H
#define RAY_CAST_H

#include "mapTiles.glsl"

struct RayCast
{
    vec2 hit_point;
    ivec2 hit_coord;
    int hit_tile_id;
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
    result.hit_tile_id = 0;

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
        vec2 v_ur = u_tile_dim * vec2(float(tile_x) + dtile_x, float(tile_y) + dtile_y) - pos - u_origin;
        
        bool is_transparent = (tile.id == TILE_TYPE_NONE ||
                                tile.id == TILE_TYPE_BUILDING ||
                                tile.dir != TILE_DIR_CENTER);
        if (!is_transparent)
        {
            result.hit_point = pos;
            result.ray_length = ray_length;
            result.hit_tile_id = tile.id;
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


#endif //RAY_CAST_H