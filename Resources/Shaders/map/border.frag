#version 460 

precision highp float;

uniform float u_y_tex_max = 0.016f;
uniform float u_thickness = 0.016f;
uniform float u_antialias = 0.0005f;
uniform vec4 u_color;
uniform vec4 u_center_color;

in vec2 v_tex_coord;
in vec4 v_color;

out vec4 FragColor;

float horizontalLineRegion(vec2 uv, float center_height, float thickness, float antialias) {
    float y_start1 = center_height - thickness / 2.f;
    float y_start2 = center_height - thickness / 2.f + antialias/2.;
    float y_end1 = center_height + thickness / 2.f - antialias/2.;
    float y_end2 = center_height + thickness / 2.f;
    return smoothstep(y_start1, y_start2, uv.y) - smoothstep(y_end1, y_end2, uv.y);
}

float horizontalLineSdf(vec2 uv, float center_height, float thickness) 
{
    return abs(uv.y - center_height) - thickness/2.;
}

void main() {

    vec3 wave_color = 10.*u_color.rgb;// v_color.rgb;

    float shape = horizontalLineRegion(v_tex_coord, -u_y_tex_max*0.3, u_thickness*0.5, u_antialias);
    shape += horizontalLineRegion(v_tex_coord,       u_y_tex_max*0.3, u_thickness*0.5, u_antialias);
    // float sdf = horizontalLineSdf(v_tex_coord, -u_y_tex_max*0., u_thickness);
    // float shape = 1. - smoothstep(0., u_antialias/2., sdf);
    // float sdf_in = horizontalLineSdf(v_tex_coord, -u_y_tex_max*0., u_thickness/8.f);
    // float shape_in = 1. - smoothstep(0., u_antialias/8., sdf_in);
    
    vec3 color = mix(vec3(0.), wave_color, shape);
    // color = mix(color, vec3(wave_color*2.), shape_in);

    FragColor = vec4(color.rgb * v_color.a * shape, v_color.a*shape);
}