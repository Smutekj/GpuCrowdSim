#version 460

precision highp float;

layout(location = 0)in vec2 a_position;

layout(location = 1)in vec3 a_center;
layout(location = 2)in vec4 a_quaternion;
layout(location = 3)in vec2 a_scale;
layout(location = 4)in uint a_material;

#line 12 0 

out vec2 v_uv;
out vec2 v_world_pos;
out flat uint v_material;

uniform mat4 u_view_projection;

vec3 qrot(vec4 q, vec3 v) {
    return v + 2.0 * cross(q.xyz, cross(q.xyz, v) + q.w * v);
}

void main() {

    vec3 local = vec3(a_position * a_scale, 0.0);
    vec3 world = a_center + qrot(normalize(a_quaternion), local);
    gl_Position = u_view_projection * vec4(world, 1.0);

    v_world_pos = a_position * a_scale + a_center.xy;
    v_uv = a_position;
    v_material = a_material;
}
