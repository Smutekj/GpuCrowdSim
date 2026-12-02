#version 460

precision highp float;

#include "render/renderComp.glsl"

layout(location = 0) in vec2 a_position;
layout(location = 1) in vec2 a_tex_pos;

layout(std430, binding = 0) readonly buffer Shapes
{
    uint shapes_count;
    uint shapes_padding1;
    uint shapes_padding2;
    uint shapes_padding3;
    ShapeVertexAttributes shapes[];
};

out vec4 v_color;
out vec2 v_uv;

uniform mat4 u_view_projection;

void main()
{
    uint index = uint(gl_InstanceID);
    vec4 a_color = shapes[index].color;
    vec2 a_world_pos = shapes[index].pos;
    vec2 a_scale = shapes[index].scale;
    float a_angle = shapes[index].angle;

    vec2 orient = vec2(cos(a_angle), sin(a_angle));

    vec2 scaled_pos = a_scale * a_position;
    vec2 transformed_pos = vec2(orient.x * scaled_pos.x - orient.y * scaled_pos.y,
                                orient.y * scaled_pos.x + orient.x * scaled_pos.y);

    gl_Position = u_view_projection * vec4(transformed_pos + a_world_pos, 0.0, 1.0);

    v_uv = a_tex_pos;
    v_color = a_color;
}
