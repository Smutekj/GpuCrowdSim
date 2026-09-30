#version 460

precision highp float;

layout(location = 0)in vec2 a_position;
layout(location = 1)in vec2 a_tex_pos;

#include "mapTiles.glsl"

struct TexRect {
    vec2 pos;
    vec2 size;
};

layout(std140, binding = TILE_ATLAS_UNIFORM_BINDING)uniform TileRects {
    TexRect tile_atlas[5];
};

out vec2 v_tex_coord;
out vec2 v_uv;
out int v_tile;
out int v_tile_dir;
out Neighbours v_neighbours;
out float v_include_border;

uniform mat4 u_view_projection;

uniform ivec2 u_chunk_coord;
uniform ivec2 u_mined_tile_coord;
uniform float u_mining_time;
uniform float u_mining_displacement_speed = 10.0;
uniform float u_mining_displacement_amplitude = 0.05;

void main() {
    
    ivec2 chunk_tile_ll = ivec2(u_chunk_coord.x * u_chunk_size, u_chunk_coord.y * u_chunk_size);
    vec2 chunk_ll = vec2(float(chunk_tile_ll.x) * u_tile_dim, float(chunk_tile_ll.y) * u_tile_dim);
    
    //! tile coord inside a chunk
    ivec2 tile_coord_offset = ivec2(mod(gl_InstanceID, u_chunk_size), gl_InstanceID / u_chunk_size);
    ivec2 tile_coord = chunk_tile_ll + tile_coord_offset;
    vec2 tile_pos = vec2(float(tile_coord.x) * u_tile_dim, float(tile_coord.y) * u_tile_dim);
    
    //! mining vibration
    float t = u_mining_time * u_mining_displacement_speed;
    vec2 mining_disp = u_mining_displacement_amplitude * u_tile_dim * vec2(sin(3.12312 * t) + cos(1.212412 * t + 0.12312), cos(4.1232 * t));
    float is_mined = float(tile_coord == u_mined_tile_coord);
    
    vec2 pos = a_position * u_tile_dim + tile_pos + is_mined * (mining_disp);
    gl_Position = u_view_projection * vec4(pos - u_origin, 0.0, 1.0);
    
    //! determine neighbourhood
    ivec2 up_coord = ivec2(tile_coord.x, tile_coord.y + 1);
    ivec2 right_coord = ivec2(tile_coord.x + 1, tile_coord.y);
    ivec2 down_coord = ivec2(tile_coord.x, tile_coord.y - 1);
    ivec2 left_coord = ivec2(tile_coord.x - 1, tile_coord.y);
    ivec2 up_right_coord = ivec2(tile_coord.x + 1, tile_coord.y + 1);
    ivec2 up_left_coord = ivec2(tile_coord.x - 1, tile_coord.y + 1);
    ivec2 down_left_coord = ivec2(tile_coord.x - 1, tile_coord.y - 1);
    ivec2 down_right_coord = ivec2(tile_coord.x + 1, tile_coord.y - 1);
    
    int up_id = mapIdFromTileCoord(up_coord);
    int right_id = mapIdFromTileCoord(right_coord);
    int down_id = mapIdFromTileCoord(down_coord);
    int left_id = mapIdFromTileCoord(left_coord);
    int up_right_id = mapIdFromTileCoord(up_right_coord);
    int up_left_id = mapIdFromTileCoord(up_left_coord);
    int down_left_id = mapIdFromTileCoord(down_left_coord);
    int down_right_id = mapIdFromTileCoord(down_right_coord);
    
    Neighbours neig;
    neig.up = int(chunks[up_id].id != TILE_TYPE_NONE && chunks[up_id].id != TILE_TYPE_BUILDING);
    neig.right = int(chunks[right_id].id != TILE_TYPE_NONE && chunks[right_id].id != TILE_TYPE_BUILDING);
    neig.down = int(chunks[down_id].id != TILE_TYPE_NONE && chunks[down_id].id != TILE_TYPE_BUILDING);
    neig.left = int(chunks[left_id].id != TILE_TYPE_NONE && chunks[left_id].id != TILE_TYPE_BUILDING);
    
    neig.up_right = int(chunks[up_right_id].id != TILE_TYPE_NONE && chunks[up_right_id].id != TILE_TYPE_BUILDING);
    neig.up_left = int(chunks[up_left_id].id != TILE_TYPE_NONE && chunks[up_left_id].id != TILE_TYPE_BUILDING);
    neig.down_left = int(chunks[down_left_id].id != TILE_TYPE_NONE && chunks[down_left_id].id != TILE_TYPE_BUILDING);
    neig.down_right = int(chunks[down_right_id].id != TILE_TYPE_NONE && chunks[down_right_id].id != TILE_TYPE_BUILDING);
    v_neighbours = neig;
    
    int id = mapIdFromTileCoord(tile_coord);
    int tile_set_id = chunks[id].id;
    v_tile = tile_set_id;
    v_tile_dir = chunks[id].dir;
    
    vec2 tex_rect_pos = tile_atlas[tile_set_id].pos;
    vec2 tex_rect_size = tile_atlas[tile_set_id].size;
    v_tex_coord = vec2(tex_rect_pos.x + tex_rect_size.x * a_position.x, tex_rect_pos.y - tex_rect_size.y * (1.0 - a_position.y));
    v_uv = a_position;
    
    //! if we are looking from too far away, do not show border
    v_include_border = float(u_view_projection[0][0] > 0.25);
}
