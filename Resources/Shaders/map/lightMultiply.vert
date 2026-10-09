#version 460 

precision highp float;

layout(location = 0) in vec2 a_position;
layout(location = 1) in vec2 a_tex_pos;

out vec2 v_tex_coord;
out vec2 v_uv;

//! position of camera w.r.t. light-buffer coordinates
uniform vec2 u_camera_ll;
uniform vec2 u_camera_size;
uniform mat4 u_view_projection;

void main() {
    
    gl_Position = vec4(a_position, 0., 1.0);
    v_uv = vec2(a_tex_pos.x*u_camera_size.x, a_tex_pos.y * u_camera_size.y) + u_camera_ll;
}
