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
    float circle_sdf = distance(uv, vec2(0.)) - 0.98;
    float angle = atan(uv.y, uv.x);
    float two_pi = 6.28;
    float bumps = step(0.5, fract(angle /two_pi * 50.));
    float width = 0.02;
    float smooth_width = 0.006;
    float shape =  smoothstep(-width/2., -width/2. + smooth_width/2., circle_sdf) -
                   smoothstep(width/2. - smooth_width/2., width/2., circle_sdf);
                         
    float alpha = bumps * shape ;
    FragColor = vec4(v_fill_color.rgb*alpha, alpha);
}                                          