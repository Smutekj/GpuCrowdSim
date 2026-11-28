#version 460

precision highp float;

in vec4 v_color;
in vec2 v_uv_world;

out vec4 FragColor;

uniform float u_half_width = 1.;

void main()
{
    float distance_from_center = abs(v_uv_world.y);
    float antialias_width = max(fwidth(v_uv_world.y), 1e-5);
    float coverage = 1.0 - smoothstep(u_half_width - antialias_width,
                                      u_half_width + antialias_width,
                                      distance_from_center);
    float alpha = v_color.a * coverage;
    FragColor = vec4(v_color.rgb * alpha, alpha);
}
