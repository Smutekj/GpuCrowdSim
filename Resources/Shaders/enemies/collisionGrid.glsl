#include "common.glsl"
#include "commonBindings.h"

struct CellListEntry
{
    uint counts[MAX_TEAMS_COUNT];
    uint heads[MAX_TEAMS_COUNT];
};

// layout(std430, binding = COLLISION_GRID_BUFFER_BINDING) buffer CollisionCellList {
//     uint count;
//     CellListEntry collision_cells[];
// };

//! neighbour_grid data
struct CollisionGridEntry {
    vec2 pos;
    vec2 vel;
    float radius;
};

struct CollisionGridNeighbours {
    uint count;
    CollisionGridEntry entries[MAX_ENTRIES_PER_COLLISION_GRID_CELL];
};

#define COLLISION_GRID_DIM 0.0625 
uniform ivec2 u_collision_grid_size;
uniform float u_collision_grid_dim;
uniform vec2 u_collision_grid_lower_left;


ivec2 collisionGridCoord(vec2 world_pos) {
    int ix = int(floor((world_pos.x - u_collision_grid_lower_left.x) / COLLISION_GRID_DIM));
    int iy = int(floor((world_pos.y - u_collision_grid_lower_left.y) / COLLISION_GRID_DIM));
    return ivec2(ix, iy);
}
int collisionGridId(vec2 world_pos)
{
    ivec2 grid_coord = collisionGridCoord(world_pos);
    return grid_coord.x + grid_coord.y * u_collision_grid_size.x;
}

int collisionGridCoordToId(ivec2 grid_coord)
{
    return grid_coord.x + grid_coord.y * u_collision_grid_size.x;
}