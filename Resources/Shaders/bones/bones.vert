#version 460

precision highp float;

layout(location = 0)in vec2 a_position;
layout(location = 1)in vec2 a_tex_pos;

//! instance attributes
layout(location = 2)in int a_bone_id;
layout(location = 3)in vec4 a_fill_color;
layout(location = 4)in vec4 a_outline_color;
layout(location = 5)in float a_value1;
layout(location = 6)in float a_value2;
layout(location = 7)in vec4 a_tex_rect;
layout(location = 8)in float a_depth;

out highp vec2 v_tex_coord;
out vec2 v_resolution;
out vec2 v_uv;
out vec4 v_fill_color;
out vec4 v_outline_color;
out float v_value1;
out float v_value2;

uniform mat4 u_view_projection;

//! global transforms SSBO
struct GlobalTransform {
    mat3 world;
};
layout(std430, binding = 10)buffer GlobalTransforms {
    GlobalTransform world_transforms[];
};

void main()
{
    mat3 world = world_transforms[a_bone_id].world;
    vec3 world_pos = world * vec3(a_position, 1.0);
    gl_Position = u_view_projection * vec4(world_pos.xy, 0.0, 1.0);
    
    vec2 tex_coord = a_tex_rect.xy;
    vec2 tex_dim = a_tex_rect.zw;
    v_tex_coord = vec2(tex_coord.x + tex_dim.x * a_tex_pos.x, tex_coord.y - tex_dim.y * (1.0 - a_tex_pos.y));
    v_fill_color = a_fill_color;
    v_outline_color = a_outline_color;
    v_value1 = a_value1;
    v_value2 = a_value2;
    v_resolution = 2.0 * vec2(
        length(vec2(world[0][0], world[0][1])),
        length(vec2(world[1][0], world[1][1]))
        );
    v_uv = a_tex_pos;
}