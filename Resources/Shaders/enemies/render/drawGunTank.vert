#version 460 core 

precision highp float;   

layout(location = 0) in vec2 a_position; 
layout(location = 1) in vec2 a_tex_pos; 

layout(location = 2) in vec4 a_color;
layout(location = 3) in vec4 a_outline_color;
layout(location = 4) in vec2 a_world_pos;
layout(location = 5) in vec2 a_scale;
layout(location = 7) in float a_body_angle;
layout(location = 6) in float a_head_angle;
layout(location = 8) in float a_radius;

layout(location = 9) in uint a_status;
layout(location = 10) in uint  a_level;
layout(location = 11) in float a_outline_width;
layout(location = 12) in uint  a_prev_anim_state_pair;
layout(location = 13) in float a_prev_time;
layout(location = 14) in uint  a_anim_state_pair;
layout(location = 15) in float a_time;

    


out vec2 v_resolution;
out vec2 v_uv; 
out vec4 v_fill_color;
out vec4 v_outline_color;
out vec2 v_scale;
out float v_corner_radius;
out float v_outline_width;
out float v_time;
out float v_head_angle;
out flat uint v_status;

uniform mat4 u_view_projection;
uniform float u_outline_width = 0.f;

void main()                                   
{                                     
    vec2 orient = vec2(cos(a_body_angle), sin(a_body_angle));
    
    vec2 scaled_pos = a_radius * a_position;
    vec2 transformed_pos = vec2(orient.x * scaled_pos.x - orient.y * scaled_pos.y,
                                orient.y * scaled_pos.x + orient.x * scaled_pos.y);
    
    gl_Position = u_view_projection * vec4(transformed_pos + a_world_pos, 0.0, 1.0);
    
    v_resolution        = vec2(2.f*a_radius);
    v_uv                = a_tex_pos;
    v_head_angle        = a_head_angle - a_body_angle;
    v_fill_color        = a_color;
    v_outline_color     = a_outline_color;   
    v_corner_radius     = 0.5;
    v_outline_width     = a_outline_width;
    v_time              = a_time;
    v_status            = a_status;
    v_scale             = a_scale;
}                                             
