#version 460 core 

precision highp float;   

#include "particle.glsl"

layout(location = 0) in vec2 a_position; 
layout(location = 1) in vec2 a_tex_pos; 

layout(std430, binding = 5)buffer ParticlesIn {
    uint particles_count_in;
    Particle particles_in[];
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
    Particle p = particles_in[gl_InstanceID];
    
    float angle = 0.;
    vec2 scaled_pos = p.size/2.f * a_position * u_particle_draw_size_factor;
    vec2 transformed_pos = vec2(cos(angle) * scaled_pos.x - sin(angle) * scaled_pos.y,
                                sin(angle) * scaled_pos.x + cos(angle) * scaled_pos.y);
    
    gl_Position = u_view_projection * vec4(transformed_pos + p.pos, 0.0, 1.0);
    
    v_resolution = vec2(p.size/2.f);
    v_uv = a_tex_pos;
    v_fill_color = u_fill_color;
    v_corner_radius = 0.5;
    v_outline_width = u_outline_width;
}                                             