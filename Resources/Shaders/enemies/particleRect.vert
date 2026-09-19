#version 460 core 

precision highp float;   

#include "enemy.glsl"

layout(location = 0) in vec2 a_position; 
layout(location = 1) in vec2 a_tex_pos; 

layout(std430, binding = ALIVE_IN_BUFFER_BINDING)buffer AliveIn {
    uint alive_in_count;
    uint alive_in_entity_ids[];
};


out vec2 v_resolution;
out vec2 v_uv;      
out vec4 v_fill_color;
out float v_corner_radius;
out float v_outline_width;

uniform mat4 u_view_projection;
uniform vec4 u_fill_color = vec4(0.0, 1.0, 1.0, 1.0);
uniform float u_outline_width = 0.f;
uniform float u_particle_draw_size_factor = 1.5;

void main()                                   
{                                     
    uint entity_id = alive_in_entity_ids[gl_InstanceID];
    Agent p = agents[entity_id];
    
    vec2 scaled_pos = p.radius * a_position * u_particle_draw_size_factor;
    vec2 transformed_pos = vec2(p.orient.x * scaled_pos.x - p.orient.y * scaled_pos.y,
                                p.orient.y * scaled_pos.x + p.orient.x * scaled_pos.y);
    
    gl_Position = u_view_projection * vec4(transformed_pos + p.pos, 0.0, 1.0);
    
    v_resolution = vec2(p.radius);
    v_uv = a_tex_pos;
    v_fill_color = u_fill_color;
    v_corner_radius = 0.5;
    v_outline_width = u_outline_width;
}                                             