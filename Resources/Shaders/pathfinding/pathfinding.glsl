#ifndef PATHFINDING_H
#define PATHFINDING_H

#include "commonBindings.h"
#include "getSetMacros.glsl"

#define PATHFINDING_BFS_STEP_LOCAL_SIZE_X 16
#define UINT_MAX 4294967295

#line 11 22

#define TILE_BLOCKS_FLOWFIELD_BIT_OFFSET    0
#define TILE_BLOCKS_UNITS_BIT_OFFSET        1
#define TILE_IS_SOLID_BIT_OFFSET            2

struct PathfindingGridCell
{
    vec2 dir_to_target[MAX_FLOWFIELDS_COUNT];
    uint is_goal[MAX_FLOWFIELDS_COUNT];
};

layout(std430, binding = PATHFINDING_GRID_BUFFER_BINDING) buffer PathfindingGridData{
    PathfindingGridCell pathfinding_grid[];
};

    

struct BfsGridCell
{
    uint g_value;
    uint prev;
    uint blocked;
};

MAKE_GETSET_UINT(BfsGridCell, Height, blocked, 16, 8);
MAKE_GETSET_UINT(BfsGridCell, Navigable, blocked, 0, 2);

layout(std140, binding = BFS_GRID_DIMENSIONS_UNIFORM_BINDING) uniform PathfindingGridDimensions
{
    vec2 u_pathfinding_grid_lower_left;
    uint u_pathfinding_grid_size;
    float u_pathfinding_grid_cell_dim;
};

layout(std430, binding = BFS_GRID_BUFFER_BINDING ) buffer BfsGridData{
    BfsGridCell bfs_grid[];
};

uint heightAt(uint grid_id)
{
    return getHeight(bfs_grid[grid_id]);
}

bool isNavigable(in BfsGridCell cell)
{
    return (getNavigable(cell) & (1u << TILE_BLOCKS_FLOWFIELD_BIT_OFFSET)) == 0u;
}

bool canWalkBetween(in BfsGridCell c1, in BfsGridCell c2)
{
    uint h1 = getHeight(c1);
    uint h2 = getHeight(c2);
    //return max(h2, h1) - min(h2, h1) <= 1 &&
    return  isNavigable(c1) &&
            isNavigable(c2);
}

bool canWalkBetween(in int tile_id1, in int tile_id2)
{
    int grid_size = int(u_pathfinding_grid_size);
    int grid_size_squared = grid_size * grid_size;
    if(tile_id1 < 0 || tile_id2 < 0 ||
       tile_id1 >= grid_size_squared || tile_id2 >= grid_size_squared)
    {
        return false;
    }
    ivec2 coord1 = ivec2(tile_id1 % grid_size, tile_id1 / grid_size);
    ivec2 coord2 = ivec2(tile_id2 % grid_size, tile_id2 / grid_size);
    if(abs(coord1.x - coord2.x) > 1 || abs(coord1.y - coord2.y) > 1)
    {
        return false;
    }
    return canWalkBetween(bfs_grid[tile_id1], bfs_grid[tile_id2]);
}

struct FrontierEntry
{
    uint grid_id;
    uint parents_g_value;
    uint g_value;
    uint parent_ids[4];
    uint parent_g_values[4];
    uint g_values[4];
};

ivec2 pathfindingGridIdToCoord(uint grid_id)
{
    return ivec2(
        grid_id%u_pathfinding_grid_size,
        grid_id/u_pathfinding_grid_size
        );
}

bool isInPathfindingGrid(ivec2 grid_coord)
{
    return  grid_coord.x >= 0 &&
            grid_coord.y >= 0 &&
            grid_coord.x < u_pathfinding_grid_size &&
            grid_coord.y < u_pathfinding_grid_size;
}
bool isAtPathfindingGridBorder(ivec2 grid_coord)
{
    return grid_coord.x == 0 ||
           grid_coord.y == 0 ||
           grid_coord.x == int(u_pathfinding_grid_size) - 1 ||
           grid_coord.y == int(u_pathfinding_grid_size) - 1;
}

uint pathfindingGridCoordToId(ivec2 grid_coord)
{
    return grid_coord.x + grid_coord.y * u_pathfinding_grid_size;
}

uint pathfindingGridAt(vec2 pos)
{
    ivec2 grid_coord = ivec2(
        floor((pos.x - u_pathfinding_grid_lower_left.x)/u_pathfinding_grid_cell_dim),
        floor((pos.y - u_pathfinding_grid_lower_left.y)/u_pathfinding_grid_cell_dim)
    );
    return pathfindingGridCoordToId(grid_coord);
}
ivec2 pathfindingGridCoordAt(vec2 pos)
{
    return ivec2(
        floor((pos.x - u_pathfinding_grid_lower_left.x)/u_pathfinding_grid_cell_dim),
        floor((pos.y - u_pathfinding_grid_lower_left.y)/u_pathfinding_grid_cell_dim)
    );
}


vec2 pathfindingGridPosAt(ivec2 grid_coord)
{
    return vec2(
        grid_coord.x * u_pathfinding_grid_cell_dim + u_pathfinding_grid_lower_left.x,
        grid_coord.y * u_pathfinding_grid_cell_dim + u_pathfinding_grid_lower_left.y
    );
}

#endif //PATHFINDING_H