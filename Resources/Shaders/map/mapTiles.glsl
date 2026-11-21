#ifndef MAP_TILES_H
#define MAP_TILES_H

#include "commonBindings.h"
#include "getSetMacros.glsl"

struct Tile {
    uint id;
    // uint dir;
};

MAKE_GETSET_UINT(Tile, Type, id, 0, 8);
MAKE_GETSET_UINT(Tile, Dir, id, 8, 8);
MAKE_GETSET_UINT(Tile, Height, id, 16, 8);
MAKE_GETSET_UINT(Tile, Navigable, id, 24, 8);

#line 18 50

bool isSolid(in Tile tile)
{
    return (getNavigable(tile) & (1u << TILE_IS_SOLID_BIT_OFFSET)) != 0u;
}
bool isNavigable(in Tile tile)
{
    return (getNavigable(tile) & (1u << TILE_BLOCKS_FLOWFIELD_BIT_OFFSET)) == 0u;
}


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

uint mapTypeAtCoord(ivec2 tile_coord)
{
    return getType(chunks[mapIdFromTileCoord(tile_coord)]);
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

uint tileTypeAt(vec2 world_pos) {
    ivec2 tile_coord = tileCoordAt(world_pos);
    return mapTypeAtCoord(tile_coord);
}
uint tileTypeAt(ivec2 tile_coord) {
    return mapTypeAtCoord(tile_coord);
}

void setTileTypeAt(ivec2 tile_coord, int tile_type)
{
    int map_id = mapIdFromTileCoord(tile_coord);
    if(map_id < 0 || map_id >= u_chunk_size*u_chunk_size * u_chunks_in_map_count* u_chunks_in_map_count)
    {
        return;
    }
    setType(chunks[map_id], uint(tile_type));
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
    
    setType(chunks[map_id], uint(tile_type));
}

// struct NavCell 
// {
//     uint data; 
// };
// #define MAKE_NAV_MAP(buffer_binding, specifiers)  \
// layout(std430, binding = buffer_binding) specifiers buffer NavMap{ \
//     NavCell nav_cells[]; \
// }; 

// MAKE_GETSET_UINT(NavCell, Height, data, 0, 8);
// MAKE_GETSET_UINT(NavCell, Navigable, data, 8, 8);
// MAKE_GETSET_UINT(NavCell, Dir, data, 16, 8);
// MAKE_GETSET_UINT(NavCell, Type, data, 24, 8);

// uint getHeightAt(uvec2 tile_coord)
// {
//     return getHeight(nav_cells[mapIdFromTileCoord(tile_coord)]);
// }

// bool isNavigable(in NavCell cell)
// {
//     return getNavigable(cell) == 0;
// }

// bool canWalkBetween(in NavCell c1, in NavCell c2)
// {
//     uint h1 = getHeight(c1);
//     uint h2 = getHeight(c2);
//     return max(h2, h1) - min(h2, h1) <= 1 &&
//         isNavigable(h1) &&
//         isNavigable(h2) ;
// }

#endif //MAP_TILES_H