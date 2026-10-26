#ifndef MAP_TILES_H
#define MAP_TILES_H

#include "commonBindings.h"

struct Tile {
    int id;
    int dir;
};

#define MAKE_HEIGHT_MAP(buffer_binding, mode)  \
layout(std430, binding = buffer_binding) buffer mode HeightMap{ \
uint heights[]; \
}; 

struct Tile2 {
    uint dir_navigable;
};

layout(std430, binding = MAP_TILES_BUFFER_BINDING)buffer Map {
    Tile chunks[];
};

layout(std140, binding = MAP_GRID_DIMENSIONS_UNIFORM_BINDING)uniform MapGridDimensions{
    vec2 u_origin;
    ivec2 u_lower_left_chunk_coord;
    int u_chunks_in_map_count;
    int u_chunk_size;
    float u_tile_dim;
};

struct Neighbours {
    int up;
    int right;
    int down;
    int left;
    
    int up_right;
    int up_left;
    int down_left;
    int down_right;
};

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

int mapTypeAtCoord(ivec2 tile_coord)
{
    return chunks[mapIdFromTileCoord(tile_coord)].id;
}
Tile mapTileAtCoord(ivec2 tile_coord)
{
    return chunks[mapIdFromTileCoord(tile_coord)];
}


ivec2 tileCoordAt(vec2 world_pos)
{
    return ivec2(
        int(floor((world_pos.x + u_origin.x) / u_tile_dim)),
        int(floor((world_pos.y + u_origin.y) / u_tile_dim))
    );
}

int tileTypeAt(vec2 world_pos) {
    ivec2 tile_coord = tileCoordAt(world_pos);
    return chunks[mapIdFromTileCoord(tile_coord)].id;
}

void setTileTypeAt(ivec2 tile_coord, int tile_type)
{
    int map_id = mapIdFromTileCoord(tile_coord);
    if(map_id < 0 || map_id >= u_chunk_size*u_chunk_size * u_chunks_in_map_count* u_chunks_in_map_count)
    {
        return;
    }
    chunks[map_id].id = tile_type;
}
void setTileTypeAt(uvec2 tile_coord, int tile_type)
{
    setTileTypeAt(ivec2(tile_coord), tile_type);
}

void setTileTypeAt(vec2 world_pos, int tile_type)
{

    int map_id = mapIdFromTileCoord(tileCoordAt(world_pos));
    if(map_id < 0 || map_id >= u_chunk_size*u_chunk_size * u_chunks_in_map_count* u_chunks_in_map_count)
    {
        return;
    }
    
    chunks[map_id].id = tile_type;
}


#endif //MAP_TILES_H