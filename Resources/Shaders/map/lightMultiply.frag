#version 460 

precision highp float;

in vec2 v_uv;

uniform sampler2D u_light;

uniform vec4 u_ambient_light = vec4(0.01, 0.05, 0.05, 1.);
uniform float u_light_hardness = 0.02;
uniform float u_light_shininess = 1.05;

out vec4 FragColor;

void main() {

    ivec2 resolution = textureSize(u_light, 0);
    vec2 texel_size = vec2(1. / float(resolution.x), 1. / float(resolution.y));
    vec2 uv_centered = v_uv + vec2(0.0*texel_size.x, 0.0*texel_size.y);
    vec4 light = texture(u_light, uv_centered);

    light = 1.f - exp(-u_light_hardness * (light + u_ambient_light));
    // light = clamp(light + u_ambient_light, vec4(0.), vec4(1.));
    FragColor = vec4(light.rgb, u_light_shininess * light.r);
}
