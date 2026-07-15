#version 460 

precision highp float;

in vec2 v_uv;

uniform sampler2D u_light;

uniform vec4 u_ambient_light = vec4(0.05, 0.05, 0.05, 1.);
uniform float u_light_falloff = 2.f;

out vec4 FragColor;

void main() {

    ivec2 resolution = textureSize(u_light, 0);
    vec2 texel_size = vec2(1. / float(resolution.x), 1. / float(resolution.y));
    vec2 offset = 0.5*texel_size;
    vec2 uv_centered = v_uv + vec2(0.5*texel_size.x, 0.5*texel_size.y);
    vec4 light = texture(u_light, uv_centered);

    light = 1.f - exp(-u_light_falloff * (light + u_ambient_light));
    // light = clamp(light + u_ambient_light, vec4(0.), vec4(1.));
    FragColor = vec4(light.rgb, 1.);
}
