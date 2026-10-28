#version 460

precision highp float;

in vec2 v_resolution;
in vec2 v_uv; 
in vec4 v_fill_color;
in vec4 v_outline_color;
in vec2 v_scale;
in float v_corner_radius;
in float v_outline_width;
in float v_smooth_factor;
in flat uint v_value1;
in flat uint v_value2;
in flat uint v_shape_type;

out vec4 FragColor;

uniform sampler2D u_texture;


float sdRoundedBox(vec2 p, vec2 size, float radius) {
    vec2 d = abs(p) - size + radius;
    return length(max(d, 0.0f)) + min(max(d.x, d.y), 0.0f) - radius;
}

void main()
{
    float border_width = v_outline_width;
    
    vec2 uv = 2.0 * v_uv - vec2(1.0);
    vec2 uv_world = uv * v_resolution/2.f;

    float sdf = sdRoundedBox(uv_world, v_scale*0.5, v_corner_radius);
    float shape_in = 1.0 - smoothstep(-v_smooth_factor/2.f - border_width / 2.0, v_smooth_factor/2.f - border_width / 2.0, sdf);
    float shape_border = smoothstep(-v_smooth_factor/2.f - border_width / 2.0, v_smooth_factor/2.f - border_width / 2.0, sdf) -
                         smoothstep(-v_smooth_factor/2.f + border_width / 2.0, v_smooth_factor/2.f + border_width / 2.0, sdf);

    float alpha = v_outline_color.a * shape_border;
    alpha = mix(alpha, v_fill_color.a, shape_in);
    vec3 color = vec3(0.); 
    color = mix(color, v_outline_color.rgb, shape_border);
    color = mix(color, v_fill_color.rgb, shape_in);
    FragColor = vec4(color * alpha , alpha);
}
