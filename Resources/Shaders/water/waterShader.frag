#version 300 es 

precision highp float;

in vec2 v_resolution;
in highp vec2 v_tex_coord;
in vec4 v_color;

uniform sampler2D u_water_buffer;
uniform float u_water_range = 1.f;

out vec4 FragColor;

void main() {
    vec2 uv = vec2((v_tex_coord.x * 2.f - 1.f), (v_tex_coord.y * 2.f - 1.f));
    vec2 uv_world = vec2(uv.x * v_resolution.x / 2.f, uv.y * v_resolution.y / 2.f);
    vec2 size_world = v_resolution / 2.f;

    // float sdf = sdRoundedBox(uv_sq, size_uv, vec2(v_corner_radius, v_corner_radius/aspect));
    vec4 result = texture(u_water_buffer, v_tex_coord);
    // vec4 color = (1.f - exp(-u_range * result));
    vec4 color = clamp(result, vec4(0.), vec4(1.));
    // float alpha = color.a;
    float alpha = min(1.f - exp(-u_water_range * result.a), 0.8);

    FragColor = vec4(color.rgb*alpha, alpha);
}