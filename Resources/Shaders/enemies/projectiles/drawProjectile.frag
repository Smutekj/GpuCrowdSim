#version 460 

precision highp float;

#include "commonCombat.h"

in vec2 v_resolution;
in vec2 v_scale;
in vec2 v_uv;
in vec2 v_tex_coord;
in vec4 v_fill_color;
in vec4 v_outline_color;
in float v_corner_radius;
in float v_outline_width;
in flat uint v_type;

uniform float u_time;
uniform float u_radius_perturbation = 0.01f;
uniform float u_radius_size_factor = 2.f;
uniform float u_radius_time_factor = 1.f;
uniform float u_threshold_value = 0.5f;
uniform float u_threshold_perturbation = 0.1f;
uniform float u_threshold_size_factor = 1.f;
uniform float u_threshold_time_factor = 1.f;

float sdRoundedBox(vec2 p, vec2 size, float radius) {
    vec2 d = abs(p) - size + radius;
    return length(max(d, 0.0f)) + min(max(d.x, d.y), 0.0f) - radius;
}

float cro(in vec2 a, in vec2 b ) { return a.x*b.y - a.y*b.x; }
float sdUnevenCapsule( in vec2 p, in vec2 pa, in vec2 pb, in float ra, in float rb )
{
    p  -= pa;
    pb -= pa;
    float h = dot(pb,pb);
    vec2  q = vec2( dot(p,vec2(pb.y,-pb.x)), dot(p,pb) )/h;
    
    //-----------
    q.x = abs(q.x);
    
    float b = ra-rb;
    vec2  c = vec2(sqrt(h-b*b),b);
    
    float k = cro(c,q);
    float m = dot(c,q);
    float n = dot(q,q);
    
         if( k < 0.0 ) return sqrt(h*(n            )) - ra;
    else if( k > c.x ) return sqrt(h*(n+1.0-2.0*q.y)) - rb;
                       return m                       - ra;
}

out vec4 FragColor;

void main() {
    
    vec2 uv = vec2((v_uv.x * 2.f - 1.f), (v_uv.y * 2.f - 1.f));
    vec2 uv_world = vec2(uv.x * v_resolution.x / 2.f, uv.y * v_resolution.y / 2.f);
    vec2 size_world = v_scale;

    float sdf = sdRoundedBox(uv_world, size_world, v_corner_radius * v_scale.y);
    switch(v_type)
    {
        case BASIC_PROJECTILE_TYPE:    
            sdf = sdUnevenCapsule(uv_world, vec2(-size_world.x*0.5, 0.), vec2(size_world.x*0.5, 0.f), size_world.y, size_world.y*0.5);
            break;

    }
    float shape = 1.f - smoothstep(-v_outline_width, 0., sdf);
    // float outline = smoothstep(-v_outline_width, -v_outline_width * 0.3f, sdf) - smoothstep(-v_outline_width * 0.7f, 0.0f, sdf);
    vec4 result = vec4(v_fill_color.rgb * v_fill_color.a * shape, v_fill_color.a * shape);
    // result = mix(result, v_outline_color, outline);
    FragColor = result;
}