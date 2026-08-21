#version 460

precision highp float;

in vec2 v_uv;
flat in int v_tile;

uniform sampler2D u_atlas;

out vec4 FragColor;

float roundedBoxSDF(vec2 CenterPosition, vec2 Size, float Radius) {
    return length(max(abs(CenterPosition) - Size + Radius, 0.0)) - Radius;
}

void main() {
    
    float empty_tile = float(v_tile == 0);
    FragColor = vec4(empty_tile);
}
