#version 460

precision highp float;

uniform float u_time;

in vec2 v_resolution;
in vec2 v_uv;
in vec4 v_fill_color;
in vec4 v_outline_color;
in float v_corner_radius;
in float v_outline_width;
// in flat v_beam_type;


#define BEAM_TYPE_LASER     0
#define BEAM_TYPE_LIGHTNING 1

out vec4 FragColor;

void main() {
    vec2 beam_scale = v_resolution * 0.5f;
    vec2 uv_world = beam_scale * (v_uv * 2.0 - 1.0);   

    float width = beam_scale.y;                  // glow falloff extent
    float core_radius = 0.0;                     

    float cap_x = beam_scale.x - width - core_radius;
    vec2 q = vec2(max(uv_world.x - cap_x, 0.0), uv_world.y);
    float sdf = length(q) - core_radius;

    float edges  = smoothstep(width, -1.6 * width, sdf);
    float center = 1.0 - smoothstep(0.0, 0.1 * width, sdf);

    vec4 color = edges * v_outline_color;
    color = mix(color, vec4(v_fill_color.rgb, color.a), center);
    FragColor = vec4(color.rgb * color.a, color.a);;
}
