#version 460 

precision highp float;

in vec2 v_resolution;
in vec2 v_tex_coord;
in vec2 v_uv;
in vec4 v_fill_color;

uniform float u_time;
uniform sampler2D u_atlas;

float sdRoundedBox(vec2 p, vec2 size, float radius) {
    vec2 d = abs(p) - size + radius;
    return length(max(d, 0.0f)) + min(max(d.x, d.y), 0.0f) - radius;
}

out vec4 FragColor;

void main() {
    vec4 sprite = texture(u_atlas, v_tex_coord);

    vec2 uv = vec2((v_uv.x * 2.f - 1.f), (v_uv.y * 2.f - 1.f));
    vec2 uv_world = vec2(uv.x * v_resolution.x / 2.f, uv.y * v_resolution.y / 2.f);
    vec2 size_world = v_resolution / 2.f;

    FragColor = vec4(sprite.rgb * sprite.a, sprite.a);
}