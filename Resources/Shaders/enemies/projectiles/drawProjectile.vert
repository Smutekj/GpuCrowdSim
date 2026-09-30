#version 460 core 

precision highp float;   

#include "projectile.glsl"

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
uniform vec4 u_fill_color = vec4(0.0, 2.0, 4.0, 1.0);
uniform float u_outline_width = 0.f;

void main()                                   
{                                     
    uint entity_id = alive_in_entity_ids[gl_InstanceID];
    Projectile p = projectiles[entity_id];
    
    vec2 orient = normalize(p.vel);
    vec2 scaled_pos = p.radius * a_position;
    vec2 transformed_pos = vec2(orient.x * scaled_pos.x - orient.y * scaled_pos.y,
                                orient.y * scaled_pos.x + orient.x * scaled_pos.y);
    
    gl_Position = u_view_projection * vec4(transformed_pos + p.pos, 0.0, 1.0);
    
    v_resolution = vec2(2.f*p.radius);
    v_uv = a_tex_pos;
    v_fill_color = 4.f*(p.team_id == 0 ? u_fill_color : vec4(1.,0.2,0.1,1.));
    v_corner_radius = 0.5;
    v_outline_width = p.radius * 0.15f;
}                                             