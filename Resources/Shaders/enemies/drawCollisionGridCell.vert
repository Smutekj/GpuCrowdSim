#version 460

precision highp float;

#include "commonBindings.h"
#include "collisionGrid.glsl"
#include "../map/mapTiles.glsl"

layout(location = 0) in vec2 a_position; 
layout(location = 1) in vec2 a_tex_pos; 

out vec2 v_resolution;
out vec2 v_uv;      
out vec4 v_fill_color;
out float v_corner_radius;
out float v_outline_width;

uniform mat4 u_view_projection;

void main()                                   
{                                     
    int grid_id = gl_InstanceID;
    uint cell_count = collision_grid[grid_id].count;
    ivec2 grid_coord = collisionGridIdToCoord(grid_id);
    vec2 cell_offset = collisionGridPosAt(grid_coord)+ vec2(collision_grid_dim/2.);

    vec2 scaled_pos = a_position * collision_grid_dim/2.;
    gl_Position = u_view_projection * vec4(scaled_pos + cell_offset, 0.0, 1.0);
    
    float grey = clamp(float(cell_count) / float(12), 0., 1.);

    v_resolution = vec2(collision_grid_dim);
    v_uv = a_tex_pos;
    v_fill_color = vec4(vec3(grey, 0, 0), grey);
    v_corner_radius = 0.0;
    v_outline_width = 0.;
}                                             
