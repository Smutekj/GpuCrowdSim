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
in float v_include_border;

uniform float u_smooth_width = 0.12;
uniform sampler2D u_atlas;
uniform sampler2D u_shadows;
uniform mat4 u_light_view;
uniform vec4 u_ground_color;

out vec4 FragColor;


#line 27 0


#define SQRT2_F 1.41421356f 

void main() 
{
    vec4 tile_color = texture(u_atlas, v_tex_coord);
    
    const vec3 tile_colors[] = {
        {0.5, 0.53, 0.53},
        {0.3, 0.4, 0.5},
        {0.8, 0.8, 0.1},
        {0.1, 0.8, 0.1},
        {0.3, 0.3, 0.3},
        {0.3, 0.3, 0.3},
    };
    tile_color.rgb = tile_colors[v_tile];

    float height = 0.;
    vec4 light_pos = u_light_view * vec4(v_world_pos, height, 1.f);
    vec3 light_uv =  light_pos.xyz / light_pos.w * 0.5 + 0.5;
    float new_fragment_depth = light_uv.z; 
    float fragment_depth = texture(u_shadows, light_uv.xy).r; 
    
    float bias = 0.00002;
    float shadow_factor = float((new_fragment_depth - bias) > fragment_depth); //! pixel we are drawing is occluded
    float shadow = mix(1.0, 0.5, shadow_factor);

    // float dirt_noise = voronoise(v_world_pos/u_tile_dim + vec2(1.123123,0.52142), 2.0, 2.0); 
    float dirt_noise = snoise(v_world_pos/u_tile_dim*0.2 + vec2(1.123123,0.52142)); 
    float dirt_shape =  1. - smoothstep(0.1, 0.5, dirt_noise);
    float grass_noise = voronoise(v_world_pos/u_tile_dim, 0.1, 1.15); 
    float grass_shape =  1. - smoothstep(0.5, 0.8, grass_noise);
        
    vec3 color = tile_colors[0];
    float alpha = 1.;
    //! ground 
    grass_noise = snoise(v_world_pos/u_tile_dim); 
    color = mix(color, vec3(60.,50.,40.)/255., grass_shape);
    color += 0.1*grass_noise * grass_shape;
    color -= 0.1*grass_noise * (1.-grass_shape);
    dirt_noise = grass_noise; 
    color = mix(color, vec3(60., 50., 40.)/255., dirt_shape);
    color += 0.1*dirt_noise * dirt_shape;
    
    color =  u_ground_color.rgb;
    color += 0.04 * dirt_noise * vec3(1.);
    FragColor = vec4(color * shadow * alpha, alpha);
}
