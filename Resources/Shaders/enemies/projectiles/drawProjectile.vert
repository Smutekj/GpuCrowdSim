#version 460 core 

precision highp float;   

#include "projectile.glsl"
#include "bufferMacros.glsl"

layout(location = 0) in vec2 a_position; 
layout(location = 1) in vec2 a_tex_pos; 

MAKE_ARRAY_BUFFER(projectile, Projectile, PROJECTILES_ARRAY_BUFFER_BINDING, readonly);
MAKE_ALIVE_IDS_IN_BUFFER(projectile, Projectile, ALIVE_IN_BUFFER_BINDING, readonly);


out vec2 v_resolution;
out vec2 v_uv;      
out vec4 v_fill_color;
out float v_corner_radius;
out float v_outline_width;

uniform mat4 u_view_projection;
uniform vec4 u_fill_color = vec4(3.0, 1.0, 0.0, 1.0);
uniform float u_outline_width = 0.f;

void main()                                   
{                                     
    uint entity_id = projectiles_alive_in[gl_InstanceID];
    Projectile p = projectiles[entity_id];
    
    vec2 orient = normalize(p.vel);
    vec2 scaled_pos = 3.*p.radius * a_position;
    vec2 transformed_pos = vec2(orient.x * scaled_pos.x - orient.y * scaled_pos.y,
                                orient.y * scaled_pos.x + orient.x * scaled_pos.y);
    
    gl_Position = u_view_projection * vec4(transformed_pos + p.pos, 0.0, 1.0);
    
    vec4 color = u_fill_color;
    const vec4 COLOR_TABLE[] = {
        vec4(0., 2.7, 5., 1.),
        vec4(2., 0.7, 0., 1.),
        vec4(0.1, 2.0, 0.1, 1.),
        vec4(1.8, 1.8, 1.8, 1.)
    };


    v_resolution = vec2(2.f*p.radius);
    v_uv = a_tex_pos;
    v_fill_color = 2.f*COLOR_TABLE[p.type];
    v_corner_radius = 0.5;
    v_outline_width = p.radius * 0.15f;
}                                             