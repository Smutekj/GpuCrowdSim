#version 460

precision highp float;

layout(location = 0)in vec2 a_position;
layout(location = 1)in vec2 a_tex_pos;

#include "../map/mapTiles.glsl"

#define MOD(num, base) num - (num / base) * base

uniform mat4 u_view_projection;
uniform uvec2 u_map_size;

ivec2 tileCoord(uint global_id)
{
    return ivec2(
        MOD(global_id, u_map_size.x),
        global_id / u_map_size.x
    );
    // uint chunks_cell_count = u_chunk_size * u_chunk_size;
    // uint chunk_id = global_id / chunks_cell_count;
    // uint local_id = MOD(global_id, chunks_cell_count);

    // uint local_x = MOD(local_id, u_chunk_size);
    // uint local_y = local_id / u_chunk_size;
    // uint chunk_x = MOD(chunk_id, u_chunks_in_map_count);
    // uint chunk_y = chunk_id / u_chunks_in_map_count;
    // return ivec2(int(chunk_x * u_chunk_size + local_x), int(chunk_y * u_chunk_size + local_y));
}

uint tileIdAt(ivec2 coord)
{
    uint chunks_cell_count = u_chunk_size * u_chunk_size;

    uint chunk_x = coord.x / u_chunk_size;
    uint chunk_y = coord.y / u_chunk_size;
    uint local_x = MOD(coord.x, u_chunk_size);
    uint local_y = MOD(coord.y, u_chunk_size);
    uint chunk_id = chunk_x + chunk_y * u_chunks_in_map_count;

    return chunk_id * chunks_cell_count + (local_x + local_y * u_chunk_size);
}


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


void main() {
    
    ivec2 tile_coord = tileCoord(gl_InstanceID);
    vec2 tile_pos = vec2(float(tile_coord.x) * u_tile_dim, float(tile_coord.y) * u_tile_dim);
    
    vec2 pos = a_position * u_tile_dim + tile_pos;
    gl_Position = u_view_projection * vec4(pos, 0.0, 1.0);
    
    int id = int(tileIdAt(tile_coord));
    int tile_set_id = int(getType(chunks[id]));
    v_tile = tile_set_id;
    v_tile_dir = int(getDir(chunks[id]));
    
    vec2 tex_rect_pos = tile_atlas[tile_set_id].pos;
    vec2 tex_rect_size = tile_atlas[tile_set_id].size;
    v_tex_coord = vec2(tex_rect_pos.x + tex_rect_size.x * a_position.x, tex_rect_pos.y - tex_rect_size.y * (1.0 - a_position.y));
    v_uv = a_position;
}
