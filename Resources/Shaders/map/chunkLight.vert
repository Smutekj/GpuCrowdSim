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

uniform mat4 u_view_projection;
uniform float u_tile_dim;
uniform int u_chunk_size;
uniform ivec2 u_lower_left_chunk_coord;
uniform int u_chunks_in_map_count;
uniform vec2 u_origin;

uniform ivec2 u_chunk_coord;

ivec2 chunkCoordFromTileCoord(ivec2 coord) {
return ivec2(coord.x / u_chunk_size, coord.y / u_chunk_size);
}

int chunkIdFromChunkCoord(ivec2 coord) {
int ix = coord.x - u_lower_left_chunk_coord.x;
int iy = coord.y - u_lower_left_chunk_coord.y;
return ix + iy * u_chunks_in_map_count;
}
int chunkIdFromTileCoord(ivec2 coord) {
return chunkIdFromChunkCoord(chunkCoordFromTileCoord(coord));
}
int mapIdFromTileCoord(ivec2 tile_coord) {

ivec2 chunk_coord = chunkCoordFromTileCoord(tile_coord);
ivec2 chunk_tile_ll = ivec2(chunk_coord.x * u_chunk_size, chunk_coord.y * u_chunk_size);
ivec2 tile_coord_offset = ivec2(tile_coord.x - chunk_tile_ll.x, tile_coord.y - chunk_tile_ll.y);

int chunk_id = chunkIdFromChunkCoord(chunk_coord);
int first_tile_id = chunk_id * u_chunk_size * u_chunk_size;
int offset = tile_coord_offset.x + tile_coord_offset.y * u_chunk_size;
return first_tile_id + offset;
}

void main() {

ivec2 chunk_tile_ll = ivec2(u_chunk_coord.x * u_chunk_size, u_chunk_coord.y * u_chunk_size);
vec2 chunk_ll = vec2(float(chunk_tile_ll.x) * u_tile_dim, float(chunk_tile_ll.y) * u_tile_dim);

//! tile coord inside a chunk
ivec2 tile_coord_offset = ivec2(mod(gl_InstanceID, u_chunk_size), gl_InstanceID / u_chunk_size);
ivec2 tile_coord = chunk_tile_ll + tile_coord_offset;
vec2 tile_pos = vec2(float(tile_coord.x) * u_tile_dim, float(tile_coord.y) * u_tile_dim);

vec2 pos = a_position * u_tile_dim + tile_pos;
gl_Position = u_view_projection * vec4(pos - u_origin, 0., 1.0);

//! determine neighbourhood
ivec2 up_coord = ivec2(tile_coord.x, tile_coord.y + 1);
ivec2 right_coord = ivec2(tile_coord.x + 1, tile_coord.y);
ivec2 down_coord = ivec2(tile_coord.x, tile_coord.y - 1);
ivec2 left_coord = ivec2(tile_coord.x - 1, tile_coord.y);

int up_id = mapIdFromTileCoord(up_coord);
int right_id = mapIdFromTileCoord(right_coord);
int down_id = mapIdFromTileCoord(down_coord);
int left_id = mapIdFromTileCoord(left_coord);

int id = mapIdFromTileCoord(tile_coord);
int tile_set_id = chunks[id].id;
v_tile = tile_set_id;
v_uv = a_position;

}
