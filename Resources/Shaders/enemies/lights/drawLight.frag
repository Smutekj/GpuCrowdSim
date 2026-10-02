#version 460 

precision highp float;

in vec2 v_resolution;
in vec2 v_uv;
in vec4 v_fill_color;

out vec4 FragColor;

void main() 
{
    vec2 uv = vec2((v_uv.x * 2.f - 1.f), (v_uv.y * 2.f - 1.f));
    float shape = 1. - step(0., distance(uv, vec2(0.)) - 0.5);
    FragColor = vec4(shape * v_fill_color.rgb * v_fill_color.a, shape * v_fill_color.a);
}