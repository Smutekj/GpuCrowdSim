#version 460

precision highp float;

#include "commonBindings.h"
#include "pathfinding.glsl"
#include "../map/mapTiles.glsl"

layout(location = 0) in vec2 a_position; 
layout(location = 1) in vec2 a_tex_pos; 

out vec2 v_resolution;
out vec2 v_uv;      
out vec2 v_dir;      
out vec4 v_fill_color;
out float v_corner_radius;
out float v_outline_width;

uniform mat4 u_view_projection;
uniform uint u_flowfield_id = 0;

void main()                                   
{                                     
    int grid_id = gl_InstanceID;
    BfsGridCell grid_cell= bfs_grid[grid_id];
    ivec2 grid_coord = pathfindingGridIdToCoord(grid_id);
    vec2 cell_offset = pathfindingGridPosAt(grid_coord)+ vec2(u_tile_dim/2.f);

    vec2 dir = pathfinding_grid[grid_id].dir_to_target[u_flowfield_id];
    
    vec2 scaled_pos = a_position * u_tile_dim/2.f;
    gl_Position = u_view_projection * vec4(scaled_pos + cell_offset, 0.0, 1.0);
    
    vec4 fill_color = vec4(0.);
    if(!isNavigable(grid_cell))
    {
        fill_color = vec4(0.3, 0., 0., 1.0);
    }

    v_resolution = vec2(u_tile_dim*2.f);
    v_uv = a_tex_pos;
    v_dir = dir;
    v_fill_color = fill_color;
    v_corner_radius = 0.0;
    v_outline_width = u_tile_dim*0.05f;
}                                             
