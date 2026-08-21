#version 460

precision highp float;

#include "mapTiles.glsl"

in vec2 v_tex_coord;
in vec2 v_uv;
flat in int v_tile;
flat in Neighbours v_neighbours;

uniform ivec2 u_chunk_coord;

uniform sampler2D u_atlas;

out vec4 FragColor;


float roundedBoxSDF(vec2 CenterPosition, vec2 Size, float Radius) {
    return length(max(abs(CenterPosition) - Size + Radius, 0.0)) - Radius;
}

void main() {
    
    vec4 tile_color = texture(u_atlas, v_tex_coord);
    
    float up = 1 - float(v_neighbours.up);
    float right = 1 - float(v_neighbours.right);
    float down = 1 - float(v_neighbours.down);
    float left = 1 - float(v_neighbours.left);
    
    vec2 uv = 2.0 * v_uv - 1.0;
    // The radius of the corners (in pixels).
    float ru = step(0.0, uv.x) * step(0.0, uv.y);
    float rd = step(0.0, uv.x) * step(0.0, - uv.y);
    float ld = step(0.0, - uv.x) * step(0.0, - uv.y);
    float lu = step(0.0, - uv.x) * step(0.0, uv.y);
    
    float radius = 1.0 * (right * down * rd + right * up * ru + left * down * ld + left * up * lu);
    
    // Calculate distance to edge.
    // float shape_sdf = roundedBoxSDF(v_uv* u_tile_size - vec2(u_tile_size/2.f), vec2(u_tile_size/2.f), radius);
    float shape_sdf = roundedBoxSDF(uv, vec2(1.0), radius);
    float shape = 1.0 - smoothstep(- 0.02, 0.0, shape_sdf);
    
    float non_empty_tile = float(v_tile > 1);
    float alpha = non_empty_tile * step(0.0, - shape_sdf) * tile_color.a;
    float brightness = dot(tile_color.rgb, vec3(0.2126, 0.7152, 0.0722));
    float brightness_multiplier = 5.0 * step(0.7, brightness);

    FragColor = vec4(brightness_multiplier * tile_color.rgb * alpha, alpha);
}
