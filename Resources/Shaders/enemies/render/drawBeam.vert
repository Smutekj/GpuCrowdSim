#version 460 core 

precision highp float;   

#include "bufferMacros.glsl"

#line 15 0
layout(location = 0) in vec2 a_position; 
layout(location = 1) in vec2 a_tex_pos; 

layout(location = 2) in vec4 a_color;
layout(location = 3) in vec4 a_outline_color;
layout(location = 4) in vec2 a_start_pos;
layout(location = 5) in vec2 a_end_pos;

layout(location = 6) in float a_width;
layout(location = 7) in float a_outline_width;
layout(location = 8) in float a_time;
layout(location = 9) in float a_data;

out vec2 v_resolution;
out vec2 v_uv;      
out vec4 v_fill_color;
out vec4 v_outline_color;
out float v_corner_radius;

uniform mat4 u_view_projection;

void main()                                   
{                                     
    vec2 orient = normalize(a_end_pos - a_start_pos);
    vec2 center = (a_start_pos + a_end_pos)/2.f + orient * a_width/4.;
    vec2 scale = vec2(distance(a_start_pos, a_end_pos)/2.f + a_width/4., a_width/2.f);

    vec2 scaled_pos =  scale * a_position;
    vec2 transformed_pos = vec2(+orient.x * scaled_pos.x - orient.y * scaled_pos.y,
                                +orient.y * scaled_pos.x + orient.x * scaled_pos.y) + center;
    gl_Position = u_view_projection * vec4(transformed_pos, 0.0, 1.0);
    
    v_resolution = 2.f * scale + vec2(a_width/2., 0.);
    v_uv = a_tex_pos;
    v_fill_color = a_color;
    v_outline_color  = a_outline_color;
    v_corner_radius = 0.1;
}                                             