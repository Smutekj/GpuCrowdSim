#include "mapTiles.glsl"

struct RayCast
{
    vec2 hit_point;
    ivec2 hit_coord;
    int hit_tile_id;
    float ray_length;
}

float cross2D(vec2 a, vec2 b)
{
    return a.x * b.y - a.y * b.x; 
}

RayCast rayCast(vec2 start, vec2 dir, float max_distance)
{
    
    RayCast result;
    result.hit_point = start + dir * max_distance;
    result.ray_length = max_distance;

    int dx = 2 * step(0.f, dir.x) - 1;
    int dy = 2 * step(0.f, dir.y) - 1;
    int dtile_x = step(0.f, dir.x);
    int dtile_y = step(0.f, dir.y);

    vec2 point = start;
    dir /= length(dir);

    vec2 start_coord = tileCoordAt(start);
    int tile_x = start_coord.x;
    int tile_y = start_coord.y;
    int tile = mapTypeAtCoord(start_coord);

    float gradient = dir.y / dir.x;
    float inv_gradient = dir.x / dir.y;
    vec2 pos = start;
    float ray_length = 0.f;
    while (ray_length < max_distance && tile == TILE_TYPE_NONE)
    {
        vec2 v_ur = u_tile_dim * vec2(tile_x + dtile_x, tile_y + dtile_y) - pos - u_origin;

        if (float(dx * dy) * cross2D(v_ur, dir) > 0.f)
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

        tile = mapTypeAtCoord(ivec2(tile_x, tile_y));
        ray_length = length(pos - start);
    }
    result.ray_length = ray_length;
    result.hit_tile_id = tile;
    result.hit_point = pos;
    result.hit_coord = ivec2(tile_x, tile_y);

    return result;
}