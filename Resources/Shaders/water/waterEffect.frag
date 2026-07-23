#version 300 es 

precision highp float;

in vec2 v_resolution;
in highp vec2 v_tex_coord;
in vec4 v_fill_color;
in vec4 v_outline_color;
in float v_corner_radius;
in float v_outline_width;
in float v_blur;

uniform float u_time;
uniform float u_radius_perturbation = 0.01f;
uniform float u_radius_size_factor = 2.f;
uniform float u_radius_time_factor = 1.f;
uniform float u_threshold_value = 0.5f;
uniform float u_threshold_perturbation = 0.1f;
uniform float u_threshold_size_factor = 1.f;
uniform float u_threshold_time_factor = 1.f;

float sdRoundedBox(vec2 p, vec2 size, float radius) {
    vec2 d = abs(p) - size + radius;
    return length(max(d, 0.0f)) + min(max(d.x, d.y), 0.0f) - radius;
}

vec3 mod289(vec3 x) {
    return x - floor(x * (1.0f / 289.0f)) * 289.0f;
}
vec4 mod289(vec4 x) {
    return x - floor(x * (1.0f / 289.0f)) * 289.0f;
}
vec4 permute(vec4 x) {
    return mod(((x * 34.0f) + 1.0f) * x, 289.0f);
}
vec4 taylorInvSqrt(vec4 r) {
    return 1.79284291400159f - 0.85373472095314f * r;
}

float hash(vec2 a) {
    return fract(sin(dot(a, vec2(3433.8f, 3843.98f))) * 45933.8f);
}
float hash(vec3 a) {
    return fract(sin(dot(a, vec3(3433.8f, 3843.98f, 125.15f))) * 45933.8f);
}

// Succint version by Fabrice
float snoise(vec2 U) {
    vec2 id = floor(U);
    U = fract(U);
    U *= U * (3.f - 2.f * U);

    vec2 A = vec2(hash(id), hash(id + vec2(0, 1))), B = vec2(hash(id + vec2(1, 0)), hash(id + vec2(1, 1))), C = mix(A, B, U.x);

    return mix(C.x, C.y, U.y);
}

out vec4 FragColor;

void main() {
    vec2 uv = vec2((v_tex_coord.x * 2.f - 1.f), (v_tex_coord.y * 2.f - 1.f));
    vec2 uv_world = vec2(uv.x * v_resolution.x / 2.f, uv.y * v_resolution.y / 2.f);
    vec2 size_world = v_resolution / 2.f;

    // float sdf = sdRoundedBox(uv_sq, size_uv, vec2(v_corner_radius, v_corner_radius/aspect));
    float sdf = sdRoundedBox(uv_world, size_world, v_corner_radius * v_resolution.y);
    float shape = 1.f - smoothstep(-v_outline_width, -v_outline_width * 0.5f, sdf);
    float outline = smoothstep(-v_outline_width, -v_outline_width * 0.5f, sdf) - smoothstep(-v_outline_width * 0.5f, 0.0f, sdf);

    vec4 result = vec4(v_fill_color.rgb * v_fill_color.a * shape, v_fill_color.a * shape);
    result = mix(result, v_outline_color, outline);

    float radius = length(uv) + u_radius_perturbation * snoise(uv * u_radius_size_factor + u_radius_time_factor * u_time);
    float threshold = u_threshold_value + u_threshold_perturbation * snoise(uv * u_threshold_size_factor + u_threshold_time_factor * u_time);
    float small_radius = 1.f - smoothstep(threshold, threshold + 0.05f, radius);
    ;
    float outer_radius = 1.f - small_radius;
    ;
    float surface = smoothstep(0.8, 0.9, radius);
    float alpha = max(0., 1.*small_radius + outer_radius *  (threshold - (radius-threshold)/(1. - threshold)))*shape;

    FragColor = vec4(result.rgb, alpha);
}