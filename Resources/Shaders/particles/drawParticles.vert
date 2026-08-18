#version 460

precision highp float;

#include "particle.glsl"

layout(location = 0)in vec2 a_position;
layout(location = 1)in vec2 a_tex_pos;

//! particles that survive into next frame
layout(std430, binding = 3)buffer ParticlesOut {
    uint particles_max_count;
    Particle particles[];
};

out vec2 v_resolution;
out highp vec2 v_tex_coord;
out vec4 v_fill_color;
out vec4 v_outline_color;
out float v_corner_radius;
out float v_outline_width;

uniform mat4 u_view_projection;

void main()
{
    Particle p = particles[gl_InstanceID];
    
    vec2 scaled_pos = p.scale * a_position;
    vec2 transformed_pos = vec2(cos(p.angle) * scaled_pos.x - sin(p.angle) * scaled_pos.y,
    sin(p.angle) * scaled_pos.x + cos(p.angle) * scaled_pos.y);
    
    gl_Position = u_view_projection * vec4(transformed_pos + p.pos, 0.0, 1.0);
    
    v_resolution = p.scale * 2.0;
    v_tex_coord = a_tex_pos;
    
    v_fill_color = p.color1;
    v_outline_color = p.color2;
    v_corner_radius = p.v1;
    v_outline_width = p.v2;
}