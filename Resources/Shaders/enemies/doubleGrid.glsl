#ifndef DOUBLE_GRID_H
#define DOUBLE_GRID_H


layout(std140, biding = BFS_GRID_DIMENSIONS_UNIFORM_BINDING) uniform 
{
    ivec2 chunks_count;    
    ivec2 chunk_size;    
    vec2 grid_lower_left;
    float grid_dim;    
};

ivec2 chunkCoords(ivec2 global_grid_coords)
{
    return ivec2(
        global_grid_coords.x / chunk_size.x,
        global_grid_coords.y / chunk_size.y,
    );
}

uint localId(ivec2 local_grid_coords)
{
    return local_grid_coords.x + local_grid_coords.y * chunk_size.x; 
}
uint chunkId(ivec2 chunk_coords)
{
    return chunk_coords.x + chunk_coords.y * chunks_count.x; 
}

ivec2 localGridCoords(ivec2 global_grid_coords)
{
    return global_grid_coords - (global_grid_coords/chunk_size) * chunk_size;
}

ivec2 globalGridCoords(uint global_id)
{
    int cells_in_chunk_count = chunk_size.x * chunk_size.y;
    int local_id = int(global_id) % cells_in_chunk_count;    
    int chunk_id = int(global_id) / cells_in_chunk_count;    
    
    ivec2 chunk_coords = ivec2(chunk_id % chunks_count.x, chunk_id / chunks_count.x);
    ivec2 local_coords = ivec2(local_id % chunk_size.x, local_id / chunk_size.x);
    
    return chunk_coords * chunk_size + local_coords;
}

uint globalId(ivec2 global_grid_coords)
{
    ivec2 chunk_coords = chunkCoords(global_grid_coords);
    ivec2 local_grid_coords = global_grid_coords - chunk_coords * chunk_size;
    int cells_in_chunk_count = chunk_size.x * chunk_size.y;

    return chunkId(chunk_coords) * (cells_in_chunk_count)  + localId(local_grid_coords);
}
    
uint globalIdAt(vec2 pos)
{
    vec2 dr = pos - grid_lower_left;
    ivec2 grid_coord = ivec2(
            floor(dr.x / grid_dim),
            floor(dr.y / grid_dim),
        );
    return globalId(grid_coord);
}
vec2 posAtGlobalid(uint global_id)
{
    ivec2 global_grid_coords = globalGridCoords(global_id);
    return grid_lower_left + vec2(global_grid_coords) * grid_dim;
}

#endif //DOUBLE_GRID_H