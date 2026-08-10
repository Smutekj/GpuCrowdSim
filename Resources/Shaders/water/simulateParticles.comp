#version 460 

precision highp float;

layout (local_size_x = 64, local_size_y = 1, local_size_z = 1) in;

//! MapGrid
struct Tile {
    int id;
    int dir;
};

layout(std430, binding = 2) buffer Map {
Tile chunks[];
};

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
    ParticleEntry entries[16];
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
uniform mat4 u_view_projection;
uniform float u_tile_dim;
uniform int u_chunk_size;
uniform ivec2 u_lower_left_chunk_coord;
uniform int u_chunks_in_map_count;
uniform vec2 u_origin;

uniform ivec2 u_chunk_coord;
uniform ivec2 u_mined_tile_coord;
uniform float u_mining_time;
uniform float u_mining_displacement_speed = 10.;
uniform float u_mining_displacement_amplitude = 0.05;

uniform float u_grid_dim = 2.;
uniform ivec2 u_grid_size;
uniform vec2 u_grid_lower_left;
uniform int u_particle_count = 0;
uniform float u_attraction = 0.000001;
uniform float u_repulsion = 0.00000001;
uniform float u_offset = 0.000005;
uniform float u_drinking_speed = 0.005;
uniform float u_drinking_player_attraction = 0.005;
uniform vec2 u_player_pos;
uniform vec2 u_player_vel;
uniform float u_force_smooth_distance = 0.05;
uniform float u_boundary_force = 0.5;
uniform float u_slow = 0.5;
uniform float u_max_vel = 0.05;
uniform float u_max_acc = 0.005;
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

ivec2 tileCoordAt(vec2 world_pos)
{
   return ivec2(
    int(floor((world_pos.x + u_origin.x) / u_tile_dim)),
    int(floor((world_pos.y + u_origin.y) / u_tile_dim))
   );
}
int mapTypeAt(vec2 world_pos)
{
   ivec2 tile_coord = ivec2(
    int(floor((world_pos.x + u_origin.x) / u_tile_dim)),
    int(floor((world_pos.y + u_origin.y) / u_tile_dim))
   );
   return chunks[mapIdFromTileCoord(tile_coord)].id;
}


Particle collideWithTile(ivec2 tile_coord, int tile_type, Particle p)
{
    if(tile_type == 0)
    {
       return p; 
    }
    Particle p_out = p;
    vec2 tile_center = vec2(float(tile_coord.x)+0.5, float(tile_coord.y)+0.5)*u_tile_dim - u_origin; 

    float dx = tile_center.x - p.pos.x;
    float overlap_x = (u_tile_dim + p.size/8.f) * 0.5f - abs(dx);

    float dy = tile_center.y - p.pos.y;
    float overlap_y = (u_tile_dim+p.size/8.f) * 0.5f - abs(dy);

    //! no overlap
    if (overlap_x <= 0 || overlap_y <= 0)
    {
        return p;
    }

    if (overlap_x < overlap_y)
    {
        p_out.pos.x += (dx > 0 ? -overlap_x : overlap_x);
        if (p_out.vel.x * dx > 0.f)
        {
            // p_out.vel.x = 0;
            p_out.vel.x = -p_out.vel.x * 0.5f;
        }
    }
    else
    {
        p_out.pos.y += (dy > 0 ? -overlap_y : overlap_y);
        if (p_out.vel.y * dy > 0.f)
        {
            // p_out.vel.y = 0;
            p_out.vel.y = -p_out.vel.y * 0.5f;
        }
    }
    

    return p_out;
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
    vec2 old_vel = p.vel;
    for(int diy = -2; diy <= 2; ++diy)
    {        
        for(int dix = -2; dix <= 2; ++dix)
        {
            ivec2 neighbour_grid_coord = ivec2(grid_coord.x + dix, grid_coord.y + diy);
            int neighbour_grid_id = coordToId(neighbour_grid_coord);
            neighbour_grid_id = clamp(neighbour_grid_id, 0, u_grid_size.x * u_grid_size.y - 1);
            int part_count = grid[neighbour_grid_id].count;

            //! particle interractions
            for(int pi = 0; pi < part_count; ++pi)
            {
                vec2 neighbour_pos = grid[neighbour_grid_id].entries[pi].pos;
                float neighbour_size = grid[neighbour_grid_id].entries[pi].size;
                
                vec2 dr = neighbour_pos - p.pos;
                float r = (length(dr) + u_offset) / p.size;
                r = max(0., r);
                float r3 = r*r*r;
                float r6 = r3 * r3;
                vec2 force = +u_attraction * dr / r3  - u_repulsion * dr/ r6;
                acc += force;
            }

            //! boundary conditions (grid + distances)
            for(int pi = 0; pi < part_count; ++pi)
            {
                vec2 neighbour_pos = grid[neighbour_grid_id].entries[pi].pos;
                float neighbour_size = grid[neighbour_grid_id].entries[pi].size;
                
                vec2 dr = neighbour_pos - p.pos;
                float dist = length(dr);
                float intersection = (p.size  + neighbour_size) - dist;
                float region = 1. - step(p.size + neighbour_size, dist);
                float boundary_force = u_boundary_force *(
                    intersection / (p.size + neighbour_size)/((dist + u_force_smooth_distance)*(dist + u_force_smooth_distance))
                )  ;
                p.vel -= boundary_force *region *dr ;
        // p.vel -= m_repulsion_force * intersection / (p1.size + p2.size) * dr / (distance + m_force_smooth_distance) * (distance + m_force_smooth_distance);
            }

        }

    }

    //! calculate gravity force
    float r = length(p.pos);
    float gravity_force = r*r / ((r + u_offset)*(r + u_offset));
    vec2 dr = -p.pos  / (r + u_offset);
    acc += u_gravity * dr;

    //! player interaction
    float player_dist = length(p.pos - u_player_pos);
    if(player_dist < p.size + 0.03)
    {
        float size_change = sqrt(u_drinking_speed*u_dt)/3.141592;
        p.size -= size_change; 
        p.size = max(p.size, 0.00001);
        p.pos += (u_player_pos - p.pos)/(player_dist + 0.00001) * size_change;
    }

    //! enviroment force
    acc -= p.vel * u_slow; 
    
    //! apply boundary conditions
    ivec2 particle_tile_coord = tileCoordAt(p.pos);
    for(int diy = -1; diy <= 1; ++diy)
    {        
        for(int dix = -1; dix <= 1; ++dix)
        {
            ivec2 tile_coord = ivec2(
                    particle_tile_coord.x + dix,
                    particle_tile_coord.y + diy);
            int tile_id = mapTypeAtCoord(tile_coord);
            p = collideWithTile(tile_coord, tile_id, p);
        }
    }
    
    float vel_change= length(acc);
    if(vel_change > u_max_acc)
        {
            acc *= (u_max_acc/vel_change) ;
        }
    float speed = length(p.vel);
    if(speed > u_max_vel)
        {
            p.vel *= (u_max_vel/vel_change) ;
        }

    p_out.pos = p.pos + p.vel * u_dt + acc * u_dt * u_dt / 2.f;
    p_out.vel = p.vel + acc* u_dt;
    p_out.size = p.size;

    speed = length(p_out.vel);
    if(speed > u_max_vel)
        {
            p_out.vel *= (u_max_vel/speed) ;
        }

    
    for(int diy = -1; diy <= 1; ++diy)
    {        
        for(int dix = -1; dix <= 1; ++dix)
        {
            ivec2 tile_coord = ivec2(
                    particle_tile_coord.x + dix,
                    particle_tile_coord.y + diy);
            int tile_id = mapTypeAtCoord(tile_coord);
            p_out = collideWithTile(tile_coord, tile_id, p_out);
        }
    }
    particles_out[part_id] = p_out; 
}
