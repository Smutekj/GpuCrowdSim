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

in vec2 v_tex_coord;
in vec2 v_uv;
flat in int v_tile;
flat in Neighbours v_neighbours;

uniform float u_tile_size;
uniform int u_chunk_size;

uniform ivec2 u_chunk_coord;

uniform sampler2D u_atlas;

out vec4 FragColor;

// float sdRoundedBox(vec2 p, vec2 size, float radius) {
// vec2 d = abs(p) - size + radius;
// return length(max(d, 0.0)) + min(max(d.x, d.y), 0.0) - radius;
// }

float roundedBoxSDF(vec2 CenterPosition, vec2 Size, float Radius) {
return length(max(abs(CenterPosition) - Size + Radius, 0.0)) - Radius;
}

void main() {

vec4 tile_color = texture(u_atlas, v_tex_coord);

float up = 1 - float(v_neighbours.up);
float right = 1 - float(v_neighbours.right);
float down = 1 - float(v_neighbours.down);
float left = 1 - float(v_neighbours.left);

vec2 uv = 2. * v_uv - 1.;
    // The radius of the corners (in pixels).
float ru = step(0., uv.x) * step(0., uv.y);
float rd = step(0., uv.x) * step(0., - uv.y);
float ld = step(0., - uv.x) * step(0., - uv.y);
float lu = step(0., - uv.x) * step(0., uv.y);

float radius = 1. * (right * down * rd + right * up * ru + left * down * ld + left * up * lu);
float up_pos = up * step(0.8, uv.y);
float down_pos = down * step(0.8, - uv.y);
float left_pos = left * step(0.8, - uv.x);
float right_pos = right * step(0.8, uv.x);

    // Calculate distance to edge.   
// float shape_sdf = roundedBoxSDF(v_uv* u_tile_size - vec2(u_tile_size/2.f), vec2(u_tile_size/2.f), radius);
float shape_sdf = roundedBoxSDF(uv, vec2(1.0), radius);
float shape = 1. - smoothstep(- 0.02, 0., shape_sdf);

float non_empty_tile = float(v_tile != 0);
float alpha = non_empty_tile * step(0., - shape_sdf) * tile_color.a;
float border_region = right_pos + up_pos + left_pos + down_pos -
    (up_pos * left_pos + left_pos * down_pos + right_pos * down_pos + right_pos * up_pos);

FragColor = vec4(mix(tile_color.rgb, vec3(0.7804, 0.7804, 0.7804), border_region) * alpha, alpha);

}
