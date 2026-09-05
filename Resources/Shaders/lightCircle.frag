#version 460

precision highp float;    

in vec2 v_resolution;
in highp vec2 v_tex_coord;      
in vec4 v_fill_color;
in vec4 v_outline_color;
in float v_corner_radius;
in float v_outline_width;
in float v_blur;

uniform float u_time;

uniform sampler2D u_texture;

out vec4 FragColor;
void main()
{

    float falloff_distance1 = v_blur;
    float falloff_distance2 = v_outline_width;
    float circle_sdf = distance(v_tex_coord, vec2(0.5)) - 0.5;
    float shape_factor = 1.-smoothstep(falloff_distance1, falloff_distance2, circle_sdf);

    FragColor = v_fill_color;
}                                          