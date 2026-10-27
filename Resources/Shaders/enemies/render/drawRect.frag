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

uniform float u_time;

uniform sampler2D u_texture;


float sdRoundedBox(vec2 p, vec2 size, float radius) {
    vec2 d = abs(p) - size + radius;
    return length(max(d, 0.0f)) + min(max(d.x, d.y), 0.0f) - radius;
}

float sdEllipse(vec2 p, vec2 size)
{
    return length(vec2(p.x/size.x, p.y / size.y)) - 1.;
}


struct Anim
{
    float gun_length;
    float gun_offset;
    float head_offset; 
};

// const Anim animation_data_in_state[] = {
//     {0.0, 0.0},
//     {0.0, 0.5},
//     {0.1, 0.5}
// };

// float linearEasingIn(float a, float b, float x)
// {
//     return a + (b - a) * x;
// }

Anim animateFrom(Anim start_state, Anim end_state, float t, float T)
{
    // Anim state = {
    //     // interpolate(start_state.gun_length, end_state.gun_length),
    //     // interpolate(start_state.gun_offset, end_state.gun_offset),
    //     // interpolate(start_state.head_length, end_state.head_offset_length)
    // };
    return start_state;
}

void main()
{
    float border_width = v_outline_width / v_resolution.x;
    const float smooth_factor = border_width*1.3;
    
    vec2 uv = 2.0 * v_uv - vec2(1.0);
    vec2 uv_world = uv * v_resolution/2.f;

    // Anim prev_start_anim = animation_data_in_state[v_prev_data];
    // Anim prev_end_anim  = animation_data_in_state[v_prev_data];
    // Anim prev_anim = animateFrom(prev_start_anim, prev_end_anim, prev_time, prev_period);
    // Anim curr_anim = animateFrom(start_anim, prev_anim, time, )

    float gun_length = v_scale.x;
    float gun_width = 0.05;
    float gun_end_length  = 0.12;
    float gun_end_width = 0.15;
    float gun_sdf = sdRoundedBox(uv - vec2(gun_length/2., 0.), vec2(gun_length, gun_width), 0.03);
    float gun_end_sdf = sdRoundedBox(uv - vec2(gun_length - gun_end_length, 0.), vec2(gun_end_length, gun_end_width), 0.02);
    float head_sdf = sdRoundedBox(uv - vec2(0., 0.), vec2(0.5, 0.5), 0.2);
    float sdf_guns =  gun_sdf;
    float head_shape = 1.0 - smoothstep(-border_width / 2.0, border_width / 2.0, head_sdf);
    float shape_guns = 1.0 - smoothstep(-border_width / 2.0, border_width / 2.0, sdf_guns);
    float border_guns = smoothstep(-border_width / 2.f, - border_width / 2.f, sdf_guns);
    float border_head =   smoothstep(-border_width / 2.f, - border_width / 2.f, head_sdf);
    
    float sdf_all =  min(head_sdf, sdf_guns);
    float shape_all = 1.0 - smoothstep(-smooth_factor + border_width / 2.0, smooth_factor + border_width / 2.0, sdf_all);

    
    float eye_height = 0.00;
    // //! eyes
    float eye_sdf = distance(uv, vec2(eye_height, 0.)) - 0.15;
    float eye = 1.0 - smoothstep(-smooth_factor, smooth_factor, eye_sdf);
    
    vec3 eye_color = vec3(0.1, 1.0, 0.0);
    vec3 attack_eye_color = vec3(1.1, 0.1, 0.0);
    if(bitfieldExtract(v_status, 0, 1) != 0u)
    {
        eye_color = attack_eye_color;
    }
    
    float alpha = shape_all;//v_outline_color.a * head_sdf;
    alpha = mix(alpha, v_fill_color.a, head_shape);
    vec3 color = v_fill_color.rgb * shape_guns;
    color = mix(color, v_outline_color.rgb, border_guns);
    color = mix(color, v_fill_color.rgb * head_shape, head_shape);
    color = mix(color, v_outline_color.rgb, border_head);
    // color = mix(color, eye_color, eye);
    FragColor = vec4(color * alpha , alpha);
}
