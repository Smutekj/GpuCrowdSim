#version 460 

precision highp float;

layout (local_size_x = 64, local_size_y = 1, local_size_z = 1) in;

struct Particle{
    vec2 pos;
    vec2 vel;
    vec2 acc;
    vec2 new_acc;
    float size;
};
layout(std430, binding = 5) buffer ParticlesIn{
Particle  particles_in[];
};

struct ParticleEntry{
    vec2 pos;
    float size;
};
struct GridNeighbours{
    int count;
    ParticleEntry entries[4];
};

layout(std430, binding = 4) buffer NeighbourGrid{
GridNeighbours grid[];
};

uniform float u_grid_dim = 2.;
uniform ivec2 u_grid_size;
uniform vec2 u_grid_lower_left;
uniform int u_particle_count = 0;

ivec2 gridCoord(vec2 world_pos) {
    int ix = int(floor((world_pos.x - u_grid_lower_left.x)/u_grid_dim));
    int iy = int(floor((world_pos.y - u_grid_lower_left.y)/u_grid_dim));
    return ivec2(
            clamp(ix, 0, u_grid_size.x-1),
            clamp(iy, 0, u_grid_size.y-1)
    );
}
int gridId(vec2 world_pos)
{
   ivec2 grid_coord = gridCoord(world_pos) ;
   return grid_coord.x + grid_coord.y * u_grid_size.x;
}



void main() {
    
    uint part_id = gl_GlobalInvocationID.x;
    
    if(part_id >= u_particle_count)
    {
        return;
    }
    int grid_id = gridId(particles_in[part_id].pos);
    
    int entry_id = grid[grid_id].count;
    ivec2 gc = gridCoord(particles_in[part_id].pos);
    atomicAdd(grid[grid_id].count, 1);
    // // grid[0].entries[0].pos = vec2(gc);
    if (entry_id < 4)
    {
        grid[grid_id].entries[entry_id].pos = particles_in[part_id].pos;
        grid[grid_id].entries[entry_id].size = particles_in[part_id].size;
    }
}
