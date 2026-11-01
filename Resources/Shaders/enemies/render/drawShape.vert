#version 460 core 

precision highp float;   

layout(location = 0) in vec2 a_position; 
layout(location = 1) in vec2 a_tex_pos; 

layout(location = 2) in vec4 a_color;
layout(location = 3) in vec4 a_outline_color;
layout(location = 4) in vec2 a_world_pos;
layout(location = 5) in vec2 a_scale;
layout(location = 6) in vec2 a_scale2;
layout(location = 7) in float a_angle;
layout(location = 8) in float a_corner_radius;
layout(location = 9) in float a_outline_width;
layout(location = 10) in float a_smooth_width;
layout(location = 11) in uint a_value1;
layout(location = 12) in uint a_value2;
layout(location = 13) in uint a_shape_type;
layout(location = 14) in uint a_depth;

out vec2 v_resolution;
out vec2 v_uv; 
out vec4 v_fill_color;
out vec4 v_outline_color;
out vec2 v_scale;
out vec2 v_scale2;
out float v_corner_radius;
out float v_outline_width;
out float v_smooth_width;
out flat uint v_value1;
out flat uint v_value2;
out flat uint v_shape_type;

uniform mat4 u_view_projection;
uniform float u_outline_width = 0.f;

void main()                                   
{                                     
    vec2 orient = vec2(cos(a_angle), sin(a_angle));
    
    vec2 scaled_pos = a_scale * a_position;
    vec2 transformed_pos = vec2(orient.x * scaled_pos.x - orient.y * scaled_pos.y,
                                orient.y * scaled_pos.x + orient.x * scaled_pos.y);
    
    gl_Position = u_view_projection * vec4(transformed_pos + a_world_pos, 0.0, 1.0);
    
    v_resolution        = vec2(2.f*a_scale);
    v_uv                = a_tex_pos;
    v_fill_color        = a_color;
    v_outline_color     = a_outline_color;   
    v_corner_radius     = a_corner_radius;
    v_outline_width     = a_outline_width;
    v_scale             = a_scale;
    v_scale2            = a_scale2;
    v_smooth_width      = a_smooth_width;
    v_value1            = a_value1;
    v_value2            = a_value2;
    v_shape_type        = a_shape_type;
}                                             