#version 460

precision highp float;

#include "render/renderComp.glsl"
#line 7 0

in vec2 v_uv; 
in vec4 v_color;

out vec4 FragColor;


void main()
{
    FragColor = v_color * vec4(v_uv, 0., 1.);
}
