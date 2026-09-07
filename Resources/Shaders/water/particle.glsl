
struct Particle {
    vec2 pos;
    vec2 vel;
    vec2 acc;
    float size;
    float pressure;
};


//! neighbour_grid data
struct ParticleEntry {
    vec2 pos;
    vec2 vel;
    float size;
    float pressure;
};

#define MAX_ENTRIES_PER_CELL  12
struct GridNeighbours {
    int count;
    ParticleEntry entries[MAX_ENTRIES_PER_CELL];
};


uniform float u_grid_dim = 2.0;
uniform ivec2 u_grid_size;
uniform vec2 u_grid_lower_left;

ivec2 gridCoord(vec2 world_pos) {
    int ix = int(floor((world_pos.x - u_grid_lower_left.x) / u_grid_dim));
    int iy = int(floor((world_pos.y - u_grid_lower_left.y) / u_grid_dim));
    return ivec2( ix, iy);
}
int gridId(vec2 world_pos)
{
    ivec2 grid_coord = gridCoord(world_pos);
    return grid_coord.x + grid_coord.y * u_grid_size.x;
}

int coordToId(ivec2 grid_coord)
{
    return grid_coord.x + grid_coord.y * u_grid_size.x;
}
