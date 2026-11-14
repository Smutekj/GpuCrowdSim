#version 460 

precision highp float;

in vec2 v_resolution;
in vec2 v_tex_coord;
in vec2 v_uv;
in vec4 v_fill_color;
in float v_corner_radius;
in float v_health_fraction;

uniform float u_time;
uniform sampler2D u_atlas;

float sdRoundedBox(vec2 p, vec2 size, float radius) {
    vec2 d = abs(p) - size + radius;
    return length(max(d, 0.0f)) + min(max(d.x, d.y), 0.0f) - radius;
}

out vec4 FragColor;

void main() {
    vec2 uv = vec2((v_uv.x * 2.f - 1.f), (v_uv.y * 2.f - 1.f));
    vec2 uv_world = vec2(uv.x * v_resolution.x / 2.f, uv.y * v_resolution.y / 2.f);
    vec2 size_world = v_resolution / 2.f;

    float v_outline_width = v_resolution.y * 0.15;
    float sdf = sdRoundedBox(uv_world, size_world, 0.5 * v_resolution.y);

    float outline = smoothstep(-v_outline_width, -v_outline_width * 0.9f, sdf) - smoothstep(-v_outline_width * 0.1f, 0.0f, sdf);
    float shape = 1. - smoothstep(-v_outline_width*0.5, 0. ,sdf);

    vec3 result = mix(vec3(1.,0.,0.), vec3(0., 1., 0.), 1.-step(v_health_fraction, v_uv.x));
    result = mix(result, vec3(0.1,0.3,0.3), outline);

    float not_full_life = float(v_health_fraction < 0.98);
    FragColor = not_full_life * vec4(result * shape, shape);
}