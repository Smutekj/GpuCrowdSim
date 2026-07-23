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

layout(std430, binding = 5) buffer ParticlesIn{
Particle  particles_in[];
};

layout(std430, binding = 6) buffer ParticlesOut{
Particle particles_out[];
};

uniform float u_grid_dim = 2.;
uniform ivec2 u_grid_size;
uniform vec2 u_grid_lower_left;
uniform int u_particle_count = 0;
uniform float u_attraction = 0.000001;
uniform float u_repulsion = 0.00000001;
uniform float u_offset = 0.000005;
uniform float u_slow = 0.5;
uniform float u_gravity = 1.;
uniform float u_dt = 0.016;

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

int coordToId(ivec2 grid_coord) 
{
    return grid_coord.x + grid_coord.y * u_grid_size.x;
}


void main() {
    
    uint part_id = gl_GlobalInvocationID.x;
    
    if(part_id >= u_particle_count)
    {
        return;
    }
    Particle p = particles_in[part_id];
    ivec2 grid_coord = gridCoord(p.pos);

    Particle p_out = p;
    //! calculate force
    vec2 acc = vec2(0.f);
    for(int diy = -2; diy <= 2; ++diy)
    {        
        for(int dix = -2; dix <= 2; ++dix)
        {
            ivec2 neighbour_grid_coord = ivec2(grid_coord.x + dix, grid_coord.y + diy);
            int neighbour_grid_id = coordToId(neighbour_grid_coord);
            neighbour_grid_id = clamp(neighbour_grid_id, 0, u_grid_size.x * u_grid_size.y - 1);
            int part_count = grid[neighbour_grid_id].count;
            for(int pi = 0; pi < part_count; ++pi)
            {
                vec2 neighbour_pos = grid[neighbour_grid_id].entries[pi].pos;
                float neighbour_size = grid[neighbour_grid_id].entries[pi].size;
                
                vec2 dr = neighbour_pos - p.pos;
                float r = (length(dr) + u_offset) / p.size;
                r = max(0.1, r);
                float r3 = r*r*r;
                float r6 = r3 * r3;
                vec2 force = +u_attraction * dr / r3  - u_repulsion * dr/ r6;
                acc += force;
            }
        }
    }
    acc += u_gravity * (-p.pos)/length(p.pos);
    acc -= p.vel * u_slow * u_dt;


    p_out.pos = p.pos + p.vel * u_dt + acc * u_dt * u_dt / 2.f;
    p_out.vel = p.vel + acc* u_dt;
    particles_out[part_id] = p_out; 
}
