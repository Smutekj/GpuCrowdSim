#version 460

precision highp float;

#include "mapTiles.glsl"

in vec2 v_tex_coord;
in vec2 v_uv;
in vec2 v_world_pos;
flat in int v_tile;
flat in int v_tile_dir;
flat in Neighbours v_neighbours;
in float v_include_border;

uniform sampler2D u_atlas;
uniform float u_smooth_width = 0.12;
uniform mat4 u_view_projection;

out vec4 FragColor;

#line 22 0

float roundedBoxSDF(vec2 CenterPosition, vec2 Size, float Radius) {
    return length(max(abs(CenterPosition) - Size + Radius, 0.0)) - Radius;
}
float sdOrientedBox( in vec2 p, in vec2 a, in vec2 b, float th )
{
    float l = length(b-a);
    vec2  d = (b-a)/l;
    vec2  q = (p-(a+b)*0.5);
          q = mat2(d.x,-d.y,d.y,d.x)*q;
          q = abs(q)-vec2(l,th)*0.5;
    return length(max(q,0.0)) + min(max(q.x,q.y),0.0);    
}

#define SQRT2_F 1.41421356f 

void main() {
    
    const vec2 tile_dir_norms[5] = {
        vec2(1., 0.),
        vec2(+1./SQRT2_F, +1./SQRT2_F),
        vec2(+1./SQRT2_F, -1./SQRT2_F),
        vec2(-1./SQRT2_F, -1./SQRT2_F),
        vec2(-1./SQRT2_F, +1./SQRT2_F)
    };

    float is_ur = float(v_tile_dir == TILE_DIR_UP_RIGHT);
    float skewed = float(v_tile_dir != TILE_DIR_CENTER);
    vec2 tile_norm = tile_dir_norms[v_tile_dir];
    vec2 sign_dir = tile_norm / abs(tile_norm);

    vec4 tile_color = texture(u_atlas, v_tex_coord);
    
    float up = 1 - float(v_neighbours.up);
    float right = 1 - float(v_neighbours.right);
    float down = 1 - float(v_neighbours.down);
    float left = 1 - float(v_neighbours.left);
    float up_right = 1 - float(v_neighbours.up_right);
    float up_left = 1 - float(v_neighbours.up_left);
    float down_left = 1 - float(v_neighbours.down_left);
    float down_right = 1 - float(v_neighbours.down_right);
    
    vec2 uv = 2.0 * v_uv - 1.0;
    // The radius of the corners (in pixels).
    float ru = step(0.0, uv.x) * step(0.0, uv.y);
    float rd = step(0.0, uv.x) * step(0.0, - uv.y);
    float ld = step(0.0, - uv.x) * step(0.0, - uv.y);
    float lu = step(0.0, - uv.x) * step(0.0, uv.y);
    
    float radius = 1.0 * (right * down * rd + right * up * ru + left * down * ld + left * up * lu);
    float width = 0.2;
    float up_pos = step(1.0 - width - radius / 2.0, uv.y);
    float down_pos = step(1.0 - width - radius / 2.0, - uv.y);
    float left_pos = step(1.0 - width - radius / 2.0, - uv.x);
    float right_pos = step(1.0 - width - radius / 2.0, uv.x);
    float up_right_pos = (up_right) * ((1.0 - up) * (1.0 - right)) * (up_pos * right_pos);
    float up_left_pos = (up_left) * ((1.0 - up) * (1.0 - left)) * (up_pos * left_pos);
    float down_left_pos = (down_left) * ((1.0 - down) * (1.0 - left)) * (down_pos * left_pos);
    float down_right_pos = (down_right) * ((1.0 - down) * (1.0 - right)) * (down_pos * right_pos);
    
    // Calculate distance to edge.
    // float shape_sdf = roundedBoxSDF(v_uv* u_tile_size - vec2(u_tile_size/2.f), vec2(u_tile_size/2.f), radius);
    float shape_sdf = roundedBoxSDF(uv, vec2(1.0), radius * 0.5);
    float shape = smoothstep(-u_smooth_width/2., 0., -shape_sdf);
    float shape_small_sdf = roundedBoxSDF(uv, vec2(1.0 - width), radius * 0.8 * 0.5);
    float shape_small = smoothstep(-u_smooth_width/2.f, u_smooth_width/2.f, -shape_small_sdf);
    vec2 left_corner_pos = vec2(-2.*sign_dir.x, 0.) +  0.6*tile_norm;
    vec2 right_corner_pos = vec2(0., -2.*sign_dir.y) +  0.6*tile_norm;
    float corner_sdf = sdOrientedBox(uv, left_corner_pos, right_corner_pos, 1.5);
    float corner_shape = (1. - smoothstep(-u_smooth_width/2.f, u_smooth_width/2.f, corner_sdf));
    
    float border_sdf = max(- shape_small_sdf, shape_sdf);
    float border = (1.0 - shape_small) * shape;
    
    float non_empty_tile = float(v_tile != TILE_TYPE_NONE && v_tile != TILE_TYPE_BUILDING);
    float alpha = mix(shape , corner_shape, skewed) * tile_color.a ;
    
    alpha = mix(alpha, 1., float(v_tile == TILE_TYPE_NONE));
    

    float height = float(v_tile != TILE_TYPE_NONE) * (3.f*u_tile_dim);
    vec4 light_pos = u_view_projection* vec4(v_world_pos, height, 1.f); 
    float depth = 0.5*(light_pos.z)/light_pos.w + 0.5;

    gl_FragDepth =  mix(1., depth, step(0.9, alpha));
}
