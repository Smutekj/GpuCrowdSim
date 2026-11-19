#version 460

precision highp float;

layout(location = 0)in vec2 a_position;
layout(location = 1)in vec2 a_tex_pos;

#line 9 0 

out vec2 v_uv;
out vec2 v_world_pos;

uniform mat4 u_view_projection;
uniform vec2 u_ground_size;

void main() {
    
    v_uv = a_position;
    
    vec2 pos = a_position * u_ground_size; 
    gl_Position = u_view_projection * vec4(pos, 0., 1.0);

    v_world_pos = pos;
}
