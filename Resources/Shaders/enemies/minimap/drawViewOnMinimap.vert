#version 460 core 

precision highp float;   

#include "commonBindings.h"
#include "agent.glsl"
#include "bufferMacros.glsl"

layout(location = 0) in vec2 a_position; 
layout(location = 1) in vec2 a_tex_pos; 


MAKE_ARRAY_BUFFER(agent, Agent, AGENTS_ARRAY_BUFFER_BINDING, readonly);
MAKE_ALIVE_IDS_IN_BUFFER(agent, Agent, ALIVE_IN_BUFFER_BINDING, readonly);


out vec2 v_resolution;
out vec2 v_tex_coord;      
out vec4 v_fill_color;
out vec4 v_outline_color;
out float v_outline_width;
out float v_corner_radius;
out float v_smooth_width;

uniform mat4 u_view_projection;

uniform ivec2 u_map_size;
uniform vec2 u_camera_center;
uniform vec2 u_camera_scale;

void main()                                   
{                                     
    vec2 scaled_pos = u_camera_scale * a_position;
    gl_Position = u_view_projection * vec4(scaled_pos + u_camera_center, 0.0, 1.0);
    
    v_resolution = vec2(2.*u_camera_scale);
    v_tex_coord = a_tex_pos;
    v_fill_color =  vec4(0.);
    v_outline_width = CONFIG_TILE_DIM*1.3;
    v_outline_color  = vec4(1);
    v_corner_radius = CONFIG_TILE_DIM*1.f;
    v_smooth_width  = CONFIG_TILE_DIM/4.f;
}                                             