#version 300 es

precision highp float;

uniform float u_time;

in vec2 v_resolution;
in highp vec2 v_tex_coord;
in vec4 v_fill_color;
in vec4 v_outline_color;
in float v_corner_radius;
in float v_outline_width;
in float v_blur;

out vec4 FragColor;

void main() {
    vec2 uv = vec2(v_tex_coord.x, (v_tex_coord.y - 0.5f) * 2.f);
    float edges = smoothstep(1.0, -1.6, abs(uv.y));
    float center = 1.  - smoothstep(0.0, 0.1, abs(uv.y));
    
    vec4 color = edges * v_outline_color;
    color = mix(color, vec4((v_fill_color.rgb), color.a), center);
    FragColor = vec4(color.rgb * color.a, color.a);
}