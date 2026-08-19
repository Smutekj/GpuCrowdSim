#version 460

precision highp float;

struct Tile {
    int id;
    int dir;
};

layout(std430, binding = 2)buffer Map {
    Tile chunks[];
};

struct Neighbours {
    int up;
    int right;
    int down;
    int left;
    
    int up_right;
    int up_left;
    int down_left;
    int down_right;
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
    float shape = step(0.0, - shape_sdf);
    float shape_small_sdf = roundedBoxSDF(uv, vec2(1.0 - width), radius * 0.8 * 0.5);
    float shape_small = step(0.0, - shape_small_sdf);
    
    float border_sdf = max(- shape_small_sdf, shape_sdf);
    float border = (1.0 - shape_small) * shape;
    
    float non_empty_tile = float(v_tile != 0);
    float alpha = non_empty_tile * shape * tile_color.a;
    float border_region = right * right_pos + up * up_pos + left * left_pos + down * down_pos -
    (up * up_pos * right * right_pos +
        up * up_pos * left * left_pos +
        down * down_pos * left * left_pos +
    down * down_pos * right * right_pos);
    border_region *= border;
    
    float up_right_circle = 1.0 - step(width, distance(vec2(1.0, 1.0), uv));
    float up_left_circle = 1.0 - step(width, distance(vec2(- 1.0, 1.0), uv));
    float down_left_circle = 1.0 - step(width, distance(vec2(- 1.0, - 1.0), uv));
    float down_right_circle = 1.0 - step(width, distance(vec2(1.0, - 1.0), uv));
    
    border_region += up_right_circle * up_right_pos +
    up_left_circle * up_left_pos +
    down_left_circle * down_left_pos +
    down_right_circle * down_right_pos;
    
    FragColor = vec4(mix(tile_color.rgb, vec3(0.7804, 0.7804, 0.7804), border_region) * alpha, alpha);
    
}
