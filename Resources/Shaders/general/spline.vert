#version 460

precision highp float;

layout(location = 0) in vec2 a_position;
layout(location = 1) in vec2 a_uv_world;
layout(location = 2) in vec4 a_color;

out vec4 v_color;
out vec2 v_uv_world;

uniform mat4 u_view_projection;

void main()
{
    gl_Position = u_view_projection * vec4(a_position, 0.0, 1.0);
    v_color = a_color;
    v_uv_world  = a_uv_world;
}
