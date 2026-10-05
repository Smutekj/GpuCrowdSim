#version 460
precision highp float;

layout(location = 0)in vec2 a_position;
layout(location = 1)in vec2 a_tex_pos;

#include "particle.glsl"
#include "bufferMacros.glsl"

layout(std140, binding = 7)uniform ParticleSpriteAtlas{
    vec4 sprite_atlas[100];
};

layout(std430, binding = 1)readonly buffer ParticleOwners {
    ParticlesDefinition definitions[];
};

MAKE_ALIVE_IN_BUFFER(particle, Particle, PARTICLES_IN_BUFFER_BINDING, readonly);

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
    Particle p = particles_alive_in[gl_InstanceID];
    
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
    
    v_fill_color = unpackUnorm4x8(p.color1);
    v_outline_color = unpackUnorm4x8(p.color2);
    v_corner_radius = p.v1;
    v_outline_width = p.v2;
}