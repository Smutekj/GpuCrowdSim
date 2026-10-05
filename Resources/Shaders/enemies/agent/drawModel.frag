#version 460 

precision highp float;

in vec2 v_resolution;
in vec2 v_tex_coord;      
in vec4 v_fill_color;

out vec4 FragColor;

void main() {
    FragColor = vec4(v_fill_color.rgb * v_fill_color.a, v_fill_color.a);
}