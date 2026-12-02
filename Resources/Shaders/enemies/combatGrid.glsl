#ifndef COMBAT_GRID_H
#define COMBAT_GRID_H

#include "commonCombat.h"
#include "commonBindings.h"

//! combat grid is implemented as a cell-list
//! each cell contains a head to the list of entities it contains
//! pointers of the list are stored inside agents themselves
struct CellListEntry
{
    uint counts[MAX_TEAMS_COUNT];
    uint heads[MAX_TEAMS_COUNT];
};

layout(std430, binding = COMBAT_GRID_BUFFER_BINDING) buffer CombatCellList {
    uint count;
    CellListEntry combat_grid[];
};

layout(std140, binding = COMBAT_GRID_DIMENSIONS_UNIFORM_BINDING)uniform CombatGridDimensions{
    ivec2 combat_grid_size;
    float combat_grid_dim;
};

#define COMBAT_GRID_BLOCK_SIZE 16
#define COMBAT_GRID_BLOCK_BIT_COUNT 4 
#ifndef MOD
#define MOD(num, base) num - (num / base) * base
#endif

/*  ivec2 combatGridIdToCoord(uint global_id)
{
    const uint chunks_cell_count = COMBAT_GRID_BLOCK_SIZE * COMBAT_GRID_BLOCK_SIZE;
    const uint chunks_count = uint(combat_grid_size.x) / COMBAT_GRID_BLOCK_SIZE;

    uint chunk_id = global_id / chunks_cell_count;
    uint local_id = MOD(global_id, chunks_cell_count);

    uint local_x = MOD(local_id, COMBAT_GRID_BLOCK_SIZE);
    uint local_y = local_id / COMBAT_GRID_BLOCK_SIZE;
    uint chunk_x = MOD(chunk_id, chunks_count);
    uint chunk_y = chunk_id / chunks_count;
    return ivec2(int(chunk_x * COMBAT_GRID_BLOCK_SIZE + local_x), int(chunk_y * COMBAT_GRID_BLOCK_SIZE + local_y));
} */ 

// uint combatGridCoordToId(ivec2 coord)
// {
//     const uint chunks_cell_count = COMBAT_GRID_BLOCK_SIZE * COMBAT_GRID_BLOCK_SIZE;
//     const uint chunks_count = uint(combat_grid_size.x) / COMBAT_GRID_BLOCK_SIZE;

//     uint chunk_x = coord.x / COMBAT_GRID_BLOCK_SIZE;
//     uint chunk_y = coord.y / COMBAT_GRID_BLOCK_SIZE;
//     uint local_x = MOD(coord.x, COMBAT_GRID_BLOCK_SIZE);
//     uint local_y = MOD(coord.y, COMBAT_GRID_BLOCK_SIZE);
//     uint chunk_id = chunk_x + chunk_y * chunks_count;

//     return chunk_id * chunks_cell_count + (local_x + local_y * COMBAT_GRID_BLOCK_SIZE);
// }
ivec2 combatGridIdToCoord(uint grid_coord)
{
    return ivec2(
        grid_coord % combat_grid_size.x,
        grid_coord / combat_grid_size.x
    );
}
uint combatGridCoordToId(ivec2 grid_coord)
{
    return uint(grid_coord.x + grid_coord.y * combat_grid_size.x);
}


ivec2 combatGridCoord(vec2 world_pos) {
    int ix = int(floor((world_pos.x) / combat_grid_dim));
    int iy = int(floor((world_pos.y) / combat_grid_dim));
    return ivec2(ix, iy);
}
uint combatGridId(vec2 world_pos)
{
    ivec2 grid_coord = combatGridCoord(world_pos);
    return combatGridCoordToId(grid_coord);
}


bool isInCombatGrid(ivec2 grid_coord)
{
    return  grid_coord.x >= 0 &&
            grid_coord.y >= 0 && 
            grid_coord.x < combat_grid_size.x &&
            grid_coord.y < combat_grid_size.y;
}

bool isInCombatGrid(vec2 world_pos)
{
    ivec2 grid_coord = combatGridCoord(world_pos);
    return isInCombatGrid(grid_coord);
}


#endif //COMBAT_GRID_H