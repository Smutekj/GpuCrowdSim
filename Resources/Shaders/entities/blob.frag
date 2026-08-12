#version 300 es

precision highp float;

in vec2 v_resolution;
in highp vec2 v_tex_coord;
in vec4 v_fill_color;
in vec4 v_outline_color;
in float v_corner_radius;
in float v_outline_width;
in float v_blur;

out vec4 FragColor;

uniform float u_freq = 0.9;
uniform float u_time;

uniform sampler2D u_texture;

float hash(vec2 a)
{
    return fract(sin(dot(a, vec2(3433.8, 3843.98))) * 45933.8);
}
float hash(vec3 a)
{
    return fract(sin(dot(a, vec3(3433.8, 3843.98, 125.15))) * 45933.8);
}

// Succint version by Fabrice
float snoise(vec2 U)
{
    vec2 id = floor(U);
    U = fract(U);
    U *= U * (3.0 - 2.0 * U);
    
    vec2 A = vec2(hash(id), hash(id + vec2(0, 1))),
    B = vec2(hash(id + vec2(1, 0)), hash(id + vec2(1, 1))),
    C = mix(A, B, U.x);
    
    return mix(C.x, C.y, U.y);
}

float snoise(vec3 P)
{
    vec3 i = floor(P);
    vec3 f = fract(P);
    
    f = f*f * (3.0 - 2.0 * f);
    
    return mix(
        mix(
            mix(hash(i + vec3(0, 0, 0)), hash(i + vec3(1, 0, 0)), f.x),
            mix(hash(i + vec3(0, 1, 0)), hash(i + vec3(1, 1, 0)), f.x),
            f.y
        ),
        mix(
            mix(hash(i + vec3(0, 0, 1)), hash(i + vec3(1, 0, 1)), f.x),
            mix(hash(i + vec3(0, 1, 1)), hash(i + vec3(1, 1, 1)), f.x),
            f.y
        ),
        f.z
    );
}

void main()
{
    const float base_radius = 0.60;
    const float smooth_factor = 0.05;
    const float border_width = 0.05;
    const float radius_pertrurbation = 0.20;
    const float perturbation_dist_factor = 3.5f;
    
    vec2 uv = 2.0 * v_tex_coord - vec2(1.0);
    vec2 uv_rad = vec2(distance(uv, vec2(0.0)), sin(atan(uv.y, uv.x)));
    
    float r1 = radius_pertrurbation * snoise(perturbation_dist_factor * uv + u_time * u_freq+ vec2(u_time * u_freq, 0.f));
    float r2 =  radius_pertrurbation * snoise(perturbation_dist_factor * uv + vec2(1.124, 5.82) + vec2(-u_time * u_freq, 0.f));
    float radius = base_radius + r1 + r2;
    float sdf = distance(uv, vec2(0.0)) - radius;
    float shape = 1.0 - smoothstep(-smooth_factor + border_width / 2.0, smooth_factor + border_width / 2.0, sdf);
    float border = smoothstep(-border_width / 2.f - smooth_factor / 2.f, - border_width / 2.f + smooth_factor / 2.f, sdf);
    // smoothstep(border_width / 2.f - smooth_factor / 2.f, border_width / 2.f + smooth_factor / 2.f, sdf);
    
    //! eyes
    float left_eye_sdf = distance(uv, vec2(0.4, 0.4)) - 0.15;
    float right_eye_sdf = distance(uv, vec2(0.4, - 0.4)) - 0.15;
    float left_eye_mid_sdf = distance(uv, vec2(0.4, + 0.4)) - 0.03;
    float right_eye_mid_sdf = distance(uv, vec2(0.4, - 0.4)) - 0.03;
    float left_eye = 1.0 - smoothstep(-smooth_factor, smooth_factor, left_eye_sdf);
    float right_eye = 1.0 - smoothstep(-smooth_factor, smooth_factor, right_eye_sdf);
    float left_eye_mid = 1.0 - smoothstep(-smooth_factor, smooth_factor, left_eye_mid_sdf);
    float right_eye_mid = 1.0 - smoothstep(-smooth_factor, smooth_factor, right_eye_mid_sdf);
    
    vec3 color = mix(v_fill_color.rgb, vec3(1.0, 0.0, 0.8824), border);
    color = mix(color, vec3(0.9843, 0.1961, 0.0), left_eye + right_eye);
    color = mix(color, vec3(0.8314, 1.0, 0.0), left_eye_mid + right_eye_mid);
    FragColor = vec4(color * shape, shape);
}