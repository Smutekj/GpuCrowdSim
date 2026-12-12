#version 460

precision highp float;

#include "mapTiles.glsl"
#include "generative/voronoise.glsl"
#include "generative/snoise.glsl"
#include "generative/fbm.glsl"

in vec2 v_uv;
in vec2 v_world_pos;
flat in uint v_material;

uniform float u_light_depth_range = 0.8625;
uniform sampler2D u_atlas;
uniform sampler2D u_shadows;
uniform mat4 u_light_view;
uniform vec4 u_ground_color;

out vec4 FragColor;

#line 22 0

float shadowFactor() 
{
    float height = 0.;
    vec4 light_pos  = u_light_view * vec4(v_world_pos, height, 1.0);
    vec3 light_uv = light_pos.xyz / light_pos.w * 0.5 + 0.5;
    

    // outside the shadow map means lit
    if (any(lessThan(light_uv.xy, vec2(0.0))) || any(greaterThan(light_uv.xy, vec2(1.0))))
    {
        return 1.0;       
    } 

    float stored = texture(u_shadows, light_uv.xy).r;

    // distance behind the caster along the light direction, in world units
    float bias = 0.00002;
    float d = (light_uv.z - stored) * u_light_depth_range - bias;   // e.g. u_bias = 0.01 * u_tile_dim

    float occluded = step(0.0, d);
    float fade     = clamp(d / (0.5 * u_tile_dim), 0.0, 1.0);    // 0 at contact, 1 far away

    return 1.0 - occluded * 0.5 * (1.0 - fade);                  // same as your mix chain
}

#define SQRT2_F 1.41421356f 

void main() 
{
    float shadow = shadowFactor();

    float alpha = 1.;
    //! ground 
    
        vec3 color =  u_ground_color.rgb;
    if(v_material == 0)
    {
        float uv_line_x = fract(v_world_pos.x / (2.*u_tile_dim));
        float uv_line_y = fract(v_world_pos.y / (2.*u_tile_dim));
        float line_width = 0.05;
        float line_smooth_width = 0.01;
        float lines_x_sdf =  smoothstep(0.,line_smooth_width,uv_line_x) - smoothstep(line_width - line_smooth_width, line_width, uv_line_x);
        float lines_y_sdf =  smoothstep(0.,line_smooth_width,uv_line_y) - smoothstep(line_width - line_smooth_width, line_width, uv_line_y);

        color += min(lines_x_sdf + lines_y_sdf, 1.) * vec3(0.3);
    }else if(v_material == 1){
        color = vec3(0,0,1);
    }else if(v_material == 3){
        color = vec3(0,1,0);
    }else{
        color = vec3(1,0,0);
    }
    FragColor = vec4(color * shadow * alpha, alpha);
}
