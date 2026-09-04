#version 460

precision highp float;

layout(location = 0)in vec2 a_position;
layout(location = 1)in vec2 a_tex_pos;

#include "mapTiles.glsl"

out vec2 v_uv;
out int v_tile;

uniform ivec2 u_chunk_coord; //! coordinate of tile inside the light buffer
uniform int u_chunk_id;
uniform float u_buffer_size; 

void main() {
    
    ivec2 lower_left_tile_coord = ivec2( u_chunk_coord.x * u_chunk_size, u_chunk_coord.y * u_chunk_size);
    ivec2 tile_coord = ivec2(mod(gl_InstanceID, u_chunk_size), gl_InstanceID / u_chunk_size) + lower_left_tile_coord;
    
    //! the range of gl_Position is [-1...1] so we normalize to 2
    float tile_dim = 2.0 / u_buffer_size;
    vec2 tile_pos = tile_dim * vec2(float(tile_coord.x), float(tile_coord.y));
    vec2 pos = a_position * tile_dim + tile_pos;
    
    gl_Position = vec4(pos - vec2(1.0), 0.0, 1.0);
    
    int tiles_in_chunk_count = u_chunk_size * u_chunk_size ;
    int tile_id = u_chunk_id * tiles_in_chunk_count + gl_InstanceID;
    int tile_set_id = chunks[tile_id].id;
    v_tile = tile_set_id;
    v_uv = a_position;
    // v_uv = vec2(
    //     float(tile_id),
    //     float(tile_set_id)
    // );
    
}
