#version 460 core

precision highp float;

struct Tile {
    int id;
    int dir;
};

layout(std430, binding = 2) buffer s_map {
Tile chunks[];
};

struct Neighbours {
int up;
int right;
int down;
int left;
};

in vec2 v_tex_coord;
flat in int v_tile;
in vec2 v_uv;
flat in Neighbours v_neighbours;

uniform float u_tile_size;
uniform int u_chunk_size;

uniform ivec2 u_chunk_coord;

out vec4 FragColor;

void main() {

float up = float(v_neighbours.up);
float right = float(v_neighbours.right);
float down = float(v_neighbours.down);
float left = float(v_neighbours.left);

FragColor = vec4(up, right, down, min(1., float(v_tile)));
}
