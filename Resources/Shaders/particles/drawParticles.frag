#version 460

precision highp float;

#include "commonBindings.h"

uniform sampler2D u_sprite_atlas;

in vec2 v_resolution;
in vec2 v_tex_coord;
in vec2 v_uv;
in vec4 v_fill_color;
in vec4 v_outline_color;
in float v_corner_radius;
in float v_outline_width;
flat in uint v_type;

float sdRoundedBox(vec2 p, vec2 half_size, float radius) {
    vec2 d = abs(p) - half_size + radius;
    return length(max(d, 0.0f)) + min(max(d.x, d.y), 0.0f) - radius;
}

float sdTriangle(vec2 p, vec2 p0, vec2 p1, vec2 p2)
{
    vec2 e0 = p1 - p0, e1 = p2 - p1, e2 = p0 - p2;
    vec2 v0 = p - p0, v1 = p - p1, v2 = p - p2;
    vec2 pq0 = v0 - e0 * clamp(dot(v0, e0) / dot(e0, e0), 0.0, 1.0);
    vec2 pq1 = v1 - e1 * clamp(dot(v1, e1) / dot(e1, e1), 0.0, 1.0);
    vec2 pq2 = v2 - e2 * clamp(dot(v2, e2) / dot(e2, e2), 0.0, 1.0);
    float s = sign(e0.x * e2.y - e0.y * e2.x);
    vec2 d = min(min(vec2(dot(pq0, pq0), s * (v0.x * e0.y - v0.y * e0.x)),
                     vec2(dot(pq1, pq1), s * (v1.x * e1.y - v1.y * e1.x))),
                 vec2(dot(pq2, pq2), s * (v2.x * e2.y - v2.y * e2.x)));
    return -sqrt(d.x) * sign(d.y);
}

out vec4 FragColor;

void main() {
    if (v_type == PARTICLE_TYPE_SPRITE)
    {
        vec4 sprite_color = texture(u_sprite_atlas, v_tex_coord);
        float alpha = v_fill_color.a * sprite_color.a;
        FragColor = vec4(v_fill_color.rgb * sprite_color.rgb * alpha, alpha);
        return;
    }

    vec2 uv = 2.*v_uv - vec2(1.);
    vec2 uv_world = uv * v_resolution/2.;
    vec2 size_world = 0.9*v_resolution/2.f;
    float corner_radius = 2.*v_corner_radius * min(size_world.x, size_world.y);
    float sdf = sdRoundedBox(uv_world, size_world, corner_radius);
    if (v_type == PARTICLE_TYPE_TRIANGLE)
    {
        sdf = sdTriangle(uv_world,
                         vec2(-size_world.x / 2.0, -size_world.y / 2.0),
                         vec2(-size_world.x / 2.0, size_world.y / 2.0),
                         vec2(size_world.x / 2.0, 0.0)) - corner_radius;
    }

    float antialias_width = max(fwidth(sdf), 1e-4);
    float shape = 1.0 - smoothstep(-antialias_width, antialias_width, sdf);
    float fill = 1.0 - smoothstep(-v_outline_width - antialias_width,
                                  -v_outline_width + antialias_width,
                                  sdf);
    float outline = max(shape - fill, 0.0);
    float fill_alpha = v_fill_color.a * fill;
    float outline_alpha = v_outline_color.a * outline;
    float alpha = fill_alpha + outline_alpha * (1.0 - fill_alpha);
    vec3 color = mix(v_fill_color.rgb, v_outline_color.rgb, outline);
    FragColor = vec4(color*alpha, alpha);
}
