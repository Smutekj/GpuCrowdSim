#include "commonBindings.h"

//! neighbour_grid data
struct CollisionGridEntry {
    vec2 pos;
    vec2 vel;
    float radius;
    uint entity_id;
};

struct CollisionGridCellList {
    uint count;
    uint head;
};
struct CollisionGridNeighbours {
    uint count;
    CollisionGridEntry entries[MAX_ENTRIES_PER_COLLISION_GRID_CELL];
};

// layout(std430, binding = COLLISION_GRID_BUFFER_BINDING)buffer CollisionGrid {
//     CollisionGridNeighbours collision_grid[];
// };
layout(std430, binding = COLLISION_GRID_BUFFER_BINDING)buffer CollisionGrid {
    CollisionGridCellList collision_grid[];
};

layout(std140, binding = COLLISION_GRID_DIMENSIONS_UNIFORM_BINDING)uniform CollisionGridDimensions{
    ivec2 collision_grid_size;
    vec2 collision_grid_lower_left;
    float collision_grid_dim;
};

ivec2 collisionGridCoord(vec2 world_pos) {
    int ix = int(floor((world_pos.x - collision_grid_lower_left.x) / collision_grid_dim));
    int iy = int(floor((world_pos.y - collision_grid_lower_left.y) / collision_grid_dim));
    return ivec2(ix, iy);
}
int collisionGridId(vec2 world_pos)
{
    ivec2 grid_coord = collisionGridCoord(world_pos);
    return grid_coord.x + grid_coord.y * collision_grid_size.x;
}

int collisionGridCoordToId(ivec2 grid_coord)
{
    return grid_coord.x + grid_coord.y * collision_grid_size.x;
}

ivec2 collisionGridIdToCoord(uint grid_id)
{
    return ivec2(
        grid_id % collision_grid_size.x,
        grid_id / collision_grid_size.x
    );
}

bool isInCollisionGrid(ivec2 grid_coord)
{
    return  grid_coord.x >= 0 &&
            grid_coord.y >= 0 && 
            grid_coord.x < collision_grid_size.x &&
            grid_coord.y < collision_grid_size.y;
}

vec2 collisionGridPosAt(ivec2 grid_coord)
{
    return vec2(
        grid_coord.x * collision_grid_dim + collision_grid_lower_left.x,
        grid_coord.y * collision_grid_dim + collision_grid_lower_left.y
    );
}
