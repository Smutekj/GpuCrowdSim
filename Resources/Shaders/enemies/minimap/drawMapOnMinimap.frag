#version 460

precision highp float;

#include "../map/mapTiles.glsl"
#include "generative/voronoise.glsl"

in vec2 v_tex_coord;
in vec2 v_uv;
flat in int v_tile;
flat in int v_tile_dir;
flat in Neighbours v_neighbours;
in float v_include_border;

uniform float u_smooth_width = 0.12;
uniform sampler2D u_atlas;

out vec4 FragColor;


float roundedBoxSDF(vec2 CenterPosition, vec2 Size, float Radius) {
    return length(max(abs(CenterPosition) - Size + Radius, 0.0)) - Radius;
}

void main() {
    
    vec2 uv = 2.0 * v_uv - 1.0;
    // Calculate distance to edge.
    float non_empty_tile = float(v_tile != TILE_TYPE_NONE && v_tile != TILE_TYPE_BUILDING);
    float alpha = mix(1., 0., float(v_tile == TILE_TYPE_NONE));
    vec3 tile_color = v_tile == TILE_TYPE_NONE ? vec3(0) : vec3(0.7, 0.7, 0.7);
    FragColor = vec4(tile_color * alpha, alpha);
}
