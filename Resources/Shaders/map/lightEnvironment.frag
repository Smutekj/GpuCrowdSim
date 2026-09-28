#version 460

precision highp float;

#include "commonBindings.h"

in vec2 v_uv;
flat in int v_tile;

uniform sampler2D u_atlas;

out vec4 FragColor;

void main()
{
    float empty_tile = float(v_tile == TILE_TYPE_NONE || v_tile == TILE_TYPE_BUILDING);
    FragColor = vec4(empty_tile);
}
