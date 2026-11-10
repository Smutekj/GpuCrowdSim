#version 460

precision highp float;

#include "mapTiles.glsl"
#include "generative/voronoise.glsl"
#include "generative/snoise.glsl"
#include "generative/fbm.glsl"

in vec2 v_tex_coord;
in vec2 v_uv;
in vec2 v_world_pos;
flat in int v_tile;
flat in int v_tile_dir;
flat in Neighbours v_neighbours;
flat in Neighbours v_neighbour_dirs;
in float v_include_border;

uniform float u_smooth_width = 0.12;
uniform float u_color_factor = 1.;
uniform sampler2D u_atlas;
uniform sampler2D u_shadows;
uniform mat4 u_light_view;
uniform vec4 u_wall_color;

out vec4 FragColor;


#line 27 0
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
     
    vec4 tile_color = texture(u_atlas, v_tex_coord);
    
    float up = 1 - float(v_neighbours.up);
    float right = 1 - float(v_neighbours.right);
    float down = 1 - float(v_neighbours.down);
    float left = 1 - float(v_neighbours.left);
    float up_right = 1 - float(v_neighbours.up_right);
    float up_left = 1 - float(v_neighbours.up_left);
    float down_left = 1 - float(v_neighbours.down_left);
    float down_right = 1 - float(v_neighbours.down_right);
    
    float is_ur = float(v_tile_dir == TILE_DIR_UP_RIGHT);
    float skewed = float(v_tile_dir != TILE_DIR_CENTER);
    vec2 tile_norm = tile_dir_norms[v_tile_dir];
    vec2 sign_dir = tile_norm / abs(tile_norm);

    vec2 uv = 2.0 * v_uv - 1.0;
    float r = step(0., uv.x) * step(abs(uv.y), uv.x);
    float l = step(0., uv.x) * step(abs(uv.y), uv.x);
    float u = step(0., uv.x) * step(abs(uv.y), uv.x);
    float d = step(0., uv.x) * step(abs(uv.y), uv.x);
    
    float ru = step(0.0, uv.x) * step(0.0, uv.y);
    float rd = step(0.0, uv.x) * step(0.0, - uv.y);
    float ld = step(0.0, - uv.x) * step(0.0, - uv.y);
    float lu = step(0.0, - uv.x) * step(0.0, uv.y);
    
    // The radius of the corners (in pixels).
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
    float shape_small_sdf = roundedBoxSDF(uv, vec2(1.0 - width), radius * 0.4);
    float shape_small = smoothstep(-u_smooth_width/2.f, u_smooth_width/2.f, -shape_small_sdf);
    vec2 left_corner_pos = vec2(-2.*sign_dir.x, 0.) +  0.*(1.f- SQRT2_F)*tile_norm/2.;
    vec2 right_corner_pos = vec2(0., -2.*sign_dir.y) +  0.*(1.f - SQRT2_F)*tile_norm/2.;
    float corner_sdf = sdOrientedBox(uv, left_corner_pos, right_corner_pos, 2.*SQRT2_F - 0.3);
    float corner_big_sdf = sdOrientedBox(uv, left_corner_pos, right_corner_pos, 2.*SQRT2_F);
    float corner_shape = (1. - smoothstep(-u_smooth_width/2.f, u_smooth_width/2.f, corner_big_sdf));
    float skewed_border_sdf = max(-corner_sdf, corner_big_sdf);
    float skewed_border_region = 1. - step(0., skewed_border_sdf);
    
    float border_sdf = max(-shape_small_sdf, shape_sdf);
    float border = (1.0 - shape_small) * shape;
    
    float non_empty_tile = float(v_tile != TILE_TYPE_NONE && v_tile != TILE_TYPE_BUILDING);
    float alpha = mix(shape, corner_shape, skewed) * tile_color.a * non_empty_tile;
    float border_region = right * right_pos + up * up_pos + left * left_pos + down * down_pos -
                            (up * up_pos * right * right_pos +
                            up * up_pos * left * left_pos +
                            down * down_pos * left * left_pos +
                            down * down_pos * right * right_pos);
    border_region *= border;
    border_region = mix(border_region, skewed_border_region, skewed);
    
    float up_right_circle = 1.0 - smoothstep(width - u_smooth_width/2., width + u_smooth_width/2., distance(vec2(1.0, 1.0), uv));
    float up_left_circle = 1.0 - smoothstep(width - u_smooth_width/2., width + u_smooth_width/2., distance(vec2(- 1.0, 1.0), uv));
    float down_left_circle = 1.0 - smoothstep(width - u_smooth_width/2., width + u_smooth_width/2., distance(vec2(- 1.0, - 1.0), uv));
    float down_right_circle = 1.0 - smoothstep(width - u_smooth_width/2., width + u_smooth_width/2., distance(vec2(1.0, - 1.0), uv));
    
    border_region +=    up_right_circle * up_right_pos +
                        up_left_circle * up_left_pos +
                        down_left_circle * down_left_pos +
                        down_right_circle * down_right_pos;
    border_region *= v_include_border;
    
    const vec3 tile_colors[] = {
        {0.3, 0.4, 0.1},
        {0.3, 0.4, 0.5},
        {0.8, 0.8, 0.1},
        {0.1, 0.8, 0.1},
        {0.3, 0.3, 0.3},
        {0.3, 0.3, 0.3},
    };
    tile_color.rgb = (v_tile == TILE_TYPE_NONE) ? tile_color.rgb : u_wall_color.rgb;
    tile_color.rgb = u_wall_color.rgb;

    
    // float height = float(v_tile != TILE_TYPE_NONE) * (3.f*u_tile_dim);
    // vec4 light_pos = u_light_view * vec4(v_world_pos, height, 1.f);
    // vec3 light_uv =  light_pos.xyz / light_pos.w * 0.5 + 0.5;
    // float new_fragment_depth = light_uv.z; 
    // float fragment_depth = texture(u_shadows, light_uv.xy).r; 
    
    // float bias = 0.00002;
    // float shadow_factor = float((new_fragment_depth - bias) > fragment_depth); //! pixel we are drawing is occluded
    // float shadow = mix(1.0, 0.5, shadow_factor);

    // vec3 color = mix(tile_color.rgb, 1.5*tile_color.rgb, border_region);
    // FragColor = vec4(color * shadow * alpha, alpha);

    float grass_noise = fbm(v_world_pos/u_tile_dim); 
    vec3 color = tile_color.rgb;
    float dirt_noise = grass_noise; 

    
    tile_color += 0.02*float(v_tile == TILE_TYPE_NONE) * dirt_noise;
    color = tile_color.rgb * u_color_factor;
    FragColor = vec4(color *  alpha, alpha);
}
