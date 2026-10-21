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
    vec2 uv = 2.*v_tex_coord - 1.;

    float falloff_distance_inner = 0.4;
    float falloff_distance_outer = 0.1;
    float circle_sdf = distance(uv, vec2(0.)) - 0.9;
    float inner_shape = (1. - step(0., circle_sdf)) * (exp(circle_sdf / falloff_distance_inner));
    float outer_shape = (step(0., circle_sdf)) * (1. - smoothstep(0.,falloff_distance_outer,circle_sdf));
    float shape_factor = inner_shape + outer_shape;  
                         
    float alpha = shape_factor * v_fill_color.a;
    FragColor = vec4(v_fill_color.rgb*alpha, alpha);
}                                          