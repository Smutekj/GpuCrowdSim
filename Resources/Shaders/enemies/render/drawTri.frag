#version 460

precision highp float;

in vec2 v_resolution;
in vec2 v_uv; 
in vec4 v_fill_color;
in vec4 v_outline_color;
in vec2 v_scale;
in float v_corner_radius;
in float v_outline_width;
in float v_time;
in flat uint v_status;

out vec4 FragColor;

uniform float u_freq = 0.9;
uniform float u_time;

uniform sampler2D u_texture;

float sdTriangleIsosceles( in vec2 p, in vec2 q, float radius)
{
    p.x = abs(p.x);
    vec2 a = p - q*clamp( dot(p,q)/dot(q,q), 0.0, 1.0 );
    vec2 b = p - q*vec2( clamp( p.x/q.x, 0.0, 1.0 ), 1.0 );
    float s = -sign( q.y );
    vec2 d = min( vec2( dot(a,a), s*(p.x*q.y-p.y*q.x) ),
                  vec2( dot(b,b), s*(p.y-q.y)  ));
    return -sqrt(d.x)*sign(d.y) - radius;
}

float sdRoundedBox(vec2 p, vec2 size, float radius) {
    vec2 d = abs(p) - size + radius;
    return length(max(d, 0.0f)) + min(max(d.x, d.y), 0.0f) - radius;
}

void main()
{
    const float base_radius = 0.60;
    const float smooth_factor = 0.02;
    float border_width = v_outline_width;
    const float radius_pertrurbation = 0.20;
    const float perturbation_dist_factor = 3.5f;
    
    vec2 uv = 2.0 * v_uv - vec2(1.0);
    vec2 uv_world = uv * v_resolution/2.f;

    vec2 uv_rotated = vec2(uv.y, -uv.x);
    float sdf = sdTriangleIsosceles(vec2(uv.y, -uv.x) - vec2(0., -0.5), v_scale / v_resolution*2.f, 0.f) - 0.06;
    float shape_center = 1.0 - smoothstep(-smooth_factor + border_width / 2.0, smooth_factor + border_width / 2.0, sdf);
    float border_center = smoothstep(-border_width / 2.f - smooth_factor / 2.f, - border_width / 2.f + smooth_factor / 2.f, sdf);
    
    // float left_gun_sdf = sdRoundedBox(uv - vec2(0.4, +0.00), vec2(0.50, 0.18), 0.1);
    // float right_gun_sdf = sdRoundedBox(uv - vec2(0.4, -0.40), vec2(0.30, 0.08), 0.1);
    // float sdf_guns =  min(left_gun_sdf, 50.);
    // float shape_guns = 1.0 - smoothstep(-border_width / 2.0, border_width / 2.0, sdf_guns);
    // float border_guns= smoothstep(-border_width / 2.f, - border_width / 2.f, sdf_guns);
    
    // float sdf_all =  min(sdf, sdf_guns);
    float sdf_all = sdTriangleIsosceles(vec2(uv.y, -uv.x) - vec2(0., -0.5), v_scale / v_resolution*2.f, 0.1f);
    float shape_all = 1.0 - smoothstep(-smooth_factor + border_width / 2.0, smooth_factor + border_width / 2.0, sdf_all);

    
    float eye_distance = 0.7;
    float eye_height = 0.00;
    // //! eyes
    float eye_sdf = distance(uv, vec2(eye_height, 0.)) - 0.15;
    // float right_eye_sdf = distance(uv, vec2(eye_height, - eye_distance/2.f)) - 0.15;
    // float left_eye_mid_sdf = distance(uv, vec2(eye_height, eye_distance/2.f)) - 0.03;
    // float right_eye_mid_sdf = distance(uv, vec2(eye_height, - eye_distance/2.f)) - 0.03;
    float eye = 1.0 - smoothstep(-smooth_factor, smooth_factor, eye_sdf);
    // float right_eye = 1.0 - smoothstep(-smooth_factor, smooth_factor, right_eye_sdf);
    // float left_eye_mid = 1.0 - smoothstep(-smooth_factor, smooth_factor, left_eye_mid_sdf);
    // float right_eye_mid = 1.0 - smoothstep(-smooth_factor, smooth_factor, right_eye_mid_sdf);
    
    vec3 eye_color = vec3(0.1, 1.0, 0.0);
    vec3 attack_eye_color = vec3(1.1, 0.1, 0.0);
    if(bitfieldExtract(v_status, 0, 1) != 0u)
    {
        eye_color = attack_eye_color;
    }
    
    float alpha =  shape_all * v_fill_color.a;
    vec3 color = v_fill_color.rgb * shape_all;
    // vec3 color = v_fill_color.rgb * shape_guns;
    // color = mix(color, v_outline_color.rgb, border_guns);
    // color = mix(color, v_fill_color.rgb, shape_center);
    color = mix(color, v_outline_color.rgb, border_center);
    // color = mix(color, eye_color, eye);
    // color = mix(color, vec3(0.2157, 0.0, 1.0), left_eye_mid + right_eye_mid);
    FragColor = vec4(color * alpha , alpha);
}
