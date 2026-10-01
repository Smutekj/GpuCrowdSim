#version 460
precision highp float;

layout(location = 0)in vec2 a_position;
layout(location = 1)in vec2 a_tex_pos;

#include "particle.glsl"

layout(std140, binding = 7)uniform ParticleSpriteAtlas{
    vec4 sprite_atlas[100];
};

layout(std430, binding = 1)buffer ParticleOwners {
    ParticlesDefinition definitions[];
};

//! particles that survive into next frame
layout(std430, binding = PARTICLES_IN_BUFFER_BINDING)buffer ParticlesIn {
    uint particles_max_count;
    uint particles_in_padding1;
    uint particles_in_padding2;
    uint particles_in_padding3;
    Particle particles[];
};

out vec2 v_resolution;
out vec2 v_tex_coord;
out vec2 v_uv;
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
    v_uv = a_tex_pos;
    
    ParticlesDefinition definition = definitions[p.owner_id];
    vec4 tex_rect = sprite_atlas[definition.sprite_id];
    vec2 tex_rect_pos = tex_rect.xy;
    vec2 tex_rect_size = tex_rect.zw;
    v_tex_coord = vec2(tex_rect_pos.x + tex_rect_size.x * a_tex_pos.x, tex_rect_pos.y - tex_rect_size.y * (1.-a_tex_pos.y));
    
    v_fill_color = p.color1;
    v_outline_color = p.color2;
    v_corner_radius = p.v1;
    v_outline_width = p.v2;
}