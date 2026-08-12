#version 300 es

precision highp float;

#include "generative/snoise.glsl"
#include "generative/fbm.glsl"

in vec2 v_resolution;
in highp vec2 v_tex_coord;
in vec4 v_fill_color;
in vec4 v_outline_color;
in float v_corner_radius;
in float v_outline_width;
in float v_blur;

out vec4 FragColor;

uniform float u_freq = 1.2;
uniform float u_time;

uniform sampler2D u_texture;

void main()
{
    const float base_radius = 0.70;
    const float smooth_factor = 0.05;
    const float border_width = 0.05;
    const float radius_pertrurbation = 0.21;
    const float perturbation_dist_factor = 3.0f;
    
    vec2 uv = 2.0 * v_tex_coord - 1.0;
    float radius = base_radius;
    float sdf = distance(uv, vec2(0.0)) - radius;
    float sdf_fire = distance(uv, vec2(0.0)) - (radius + 0.1);
    float shape = 1.0 - smoothstep(-smooth_factor + border_width / 2.0, smooth_factor + border_width / 2.0, sdf);
    float shape_fire = smoothstep(-0.2, 0.0, sdf_fire) - smoothstep(0.15, 0.3, sdf_fire);
    float aspect = v_resolution.x / v_resolution.y;
    vec2 st = vec2(v_tex_coord.x * aspect, v_tex_coord.y) * 1.5;
    // st += st * abs(sin(u_time*0.1)*3.0);
    vec3 color = vec3(0.0);
    
    vec2 out_dir = -uv;
    out_dir = out_dir / length(out_dir);
    vec2 q = vec2(0.0);
    q.x = fbm(st + 0.116 * out_dir * u_time);
    q.y = fbm(st + 0.212 * out_dir * u_time);
    
    vec2 r = vec2(0.0);
    r.x = fbm(vec3(st + vec2(1.7, 9.2), 0.15 * u_time));
    r.y = fbm(vec3(st + vec2(8.3, 2.8), 0.126 * u_time));
    float f = fbm(st + vec2(8.3, 2.8) + vec2(-u_time * u_freq, 0.f));
    
   	float strength = floor(uv.x+1.);
	float T3 = max(3.,1.25*strength)*u_time;
	uv.x = mod(uv.x,1.)-0.5;
	uv.y -= 0.25;
	float n = fbm(uv - out_dir * T3); 
    // f = n;
    
    //! eyes
    float left_eye_sdf = distance(uv, vec2(0.4, 0.4)) - 0.15;
    float right_eye_sdf = distance(uv, vec2(0.4, - 0.4)) - 0.15;
    float left_eye_mid_sdf = distance(uv, vec2(0.4, + 0.4)) - 0.03;
    float right_eye_mid_sdf = distance(uv, vec2(0.4, - 0.4)) - 0.03;
    float left_eye = 1.0 - smoothstep(-smooth_factor, smooth_factor, left_eye_sdf);
    float right_eye = 1.0 - smoothstep(-smooth_factor, smooth_factor, right_eye_sdf);
    float left_eye_mid = 1.0 - smoothstep(-smooth_factor, smooth_factor, left_eye_mid_sdf);
    float right_eye_mid = 1.0 - smoothstep(-smooth_factor, smooth_factor, right_eye_mid_sdf);
    
    vec3 color_body = v_fill_color.rgb; //mix(v_fill_color.rgb, vec3(1.0, 0.0, 0.8824), border);
    color_body = mix(color_body, vec3(0.9843, 0.1961, 0.0), left_eye + right_eye);
    color_body = mix(color_body, vec3(0.8314, 1.0, 0.0), left_eye_mid + right_eye_mid);
    
    vec4 res = vec4(color_body * shape, shape) + vec4(2.0 * v_outline_color * (f * f*f + 0.6 * f*f + 0.5 * f) * shape_fire);
    res.a = clamp(res.a, 0.0, 1.0);
    FragColor = res;
}