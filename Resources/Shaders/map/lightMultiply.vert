#version 460 

precision highp float;

layout(location = 0) in vec2 a_position;
layout(location = 1) in vec2 a_tex_pos;

out vec2 v_tex_coord;
out vec2 v_uv;

void main() {
    gl_Position = vec4(a_position, 0., 1.0);
    v_uv = a_tex_pos;
}
