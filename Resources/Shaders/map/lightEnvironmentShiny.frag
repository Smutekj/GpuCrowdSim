#version 460

precision highp float;

in vec2 v_uv;
flat in int v_tile;

uniform vec3 u_shine_color = vec3(1., 1., 1.);
uniform sampler2D u_atlas;

out vec4 FragColor;

float roundedBoxSDF(vec2 CenterPosition, vec2 Size, float Radius) {
    return length(max(abs(CenterPosition) - Size + Radius, 0.0)) - Radius;
}

void main() {
    
    float shiny_tile = float(v_tile == 2);
    FragColor = vec4(shiny_tile * u_shine_color, 1.);
}
