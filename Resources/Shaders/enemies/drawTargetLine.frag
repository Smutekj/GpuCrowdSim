#version 460 

precision highp float;

in vec2 v_resolution;
in vec2 v_tex_coord;
in vec4 v_fill_color;

uniform float u_time;

float sdRoundedBox(vec2 p, vec2 size, float radius) {
    vec2 d = abs(p) - size + radius;
    return length(max(d, 0.0f)) + min(max(d.x, d.y), 0.0f) - radius;
}

out vec4 FragColor;

void main() {
    vec2 uv = vec2((v_tex_coord.x * 2.f - 1.f), (v_tex_coord.y * 2.f - 1.f));
    FragColor = v_fill_color;
}