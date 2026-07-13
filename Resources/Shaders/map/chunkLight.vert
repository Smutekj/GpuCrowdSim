#version 460 

precision highp float;

layout(location = 0) in vec2 a_position;
layout(location = 1) in vec2 a_tex_pos;

struct Tile {
    int id;
    int dir;
};

layout(std430, binding = 2) buffer Map {
Tile chunks[];
};

out vec2 v_uv;
out int v_tile;

uniform int u_chunk_size;
uniform int u_chunks_in_map_count;

ivec2 chunkCoordFromTileCoord(ivec2 coord) {
return ivec2(coord.x / u_chunk_size, coord.y / u_chunk_size);
}

void main() {

int tiles_in_chunk = u_chunk_size * u_chunk_size;
int chunk_id = gl_InstanceID / tiles_in_chunk;
ivec2 chunk_coord = ivec2(mod(chunk_id, u_chunks_in_map_count), chunk_id / u_chunks_in_map_count);

//! tile coord inside a chunk
ivec2 tile_coord_offset = ivec2(mod(gl_InstanceID, u_chunk_size), mod(gl_InstanceID / u_chunk_size, u_chunk_size));
ivec2 tile_coord = ivec2(chunk_coord.x * u_chunk_size, chunk_coord.y * u_chunk_size) + tile_coord_offset;

//! the range of gl_Position is [-1...1] so we normalize to 2
float world_size = float(u_chunk_size * u_chunks_in_map_count);
float tile_dim = 2. / world_size;
vec2 tile_pos = tile_dim * vec2(float(tile_coord.x), float(tile_coord.y));
vec2 pos = a_position * tile_dim + tile_pos;
gl_Position = vec4(pos - vec2(1.), 0., 1.0);

int tile_set_id = chunks[gl_InstanceID].id;
v_tile = tile_set_id;
v_uv = a_position;

}
