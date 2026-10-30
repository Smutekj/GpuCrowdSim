#version 300 es 

precision highp float;

uniform float u_thickness = 0.016f;
uniform float u_antialias = 0.001f;

in vec2 v_tex_coord;
in vec4 v_color;

out vec4 FragColor;

float horizontalLineRegion(vec2 uv, float center_height, float thickness, float antialias) {
    float y_start1 = center_height - thickness / 2.f;
    float y_start2 = center_height - thickness / 2.f + antialias / 2.f;
    float y_end1 = center_height + thickness / 2.f - antialias / 2.f;
    float y_end2 = center_height + thickness / 2.f;
    return smoothstep(y_start1, y_start2, uv.y) - smoothstep(y_end1, y_end2, uv.y);
}

void main() {

    vec3 wave_color = v_color.rgb;

    float region = horizontalLineRegion(v_tex_coord, 0.f, u_thickness*2., u_antialias);

    FragColor = vec4(v_color.rgb * v_color.a * region, v_color.a * region);
}