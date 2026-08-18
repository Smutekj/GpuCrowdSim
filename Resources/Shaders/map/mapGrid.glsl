//! structs and uniforms that represent the map grid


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

int mapTypeAtCoord(ivec2 tile_coord) {
    return chunks[mapIdFromTileCoord(tile_coord)].id;
}

ivec2 tileCoordAt(vec2 world_pos) {
    return ivec2(int(floor((world_pos.x + u_origin.x) / u_tile_dim)), int(floor((world_pos.y + u_origin.y) / u_tile_dim)));
}
int mapTypeAt(vec2 world_pos) {
    ivec2 tile_coord = ivec2(int(floor((world_pos.x + u_origin.x) / u_tile_dim)), int(floor((world_pos.y + u_origin.y) / u_tile_dim)));
    return chunks[mapIdFromTileCoord(tile_coord)].id;
}