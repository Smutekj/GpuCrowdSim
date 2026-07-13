#version 460 

precision highp float;

struct Tile {
    int id;
    int dir;
};

layout(std430, binding = 2) buffer Map {
Tile chunks[];
};
struct Neighbours {
int up;
int right;
int down;
int left;
};

in vec2 v_uv;
flat in int v_tile;

uniform float u_tile_size;
uniform int u_chunk_size;

uniform ivec2 u_chunk_coord;

uniform sampler2D u_atlas;

out vec4 FragColor;

float roundedBoxSDF(vec2 CenterPosition, vec2 Size, float Radius) {
    return length(max(abs(CenterPosition) - Size + Radius, 0.0)) - Radius;
}

void main() {

    float empty_tile = float(v_tile == 0);
    FragColor = vec4(empty_tile);
}
