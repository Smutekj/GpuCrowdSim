#version 460 

precision highp float;

in vec2 v_uv;

uniform sampler2D u_light;
uniform sampler2D u_environment;

uniform float u_diffusivity = 0.05;
uniform float u_dt = 0.000001;

uniform float u_absorptivity = 10000.f;
uniform float u_cutoff = 50.f;

out vec4 FragColor;

void main() {

    ivec2 resolution = textureSize(u_light, 0);
    vec2 texel_size = vec2(1. / float(resolution.x), 1. / float(resolution.y));
    vec2 offset = 1.0*texel_size;
    vec2 uv_centered = v_uv + vec2(0.0*texel_size.x, 0.0*texel_size.y);

    vec4 center = texture(u_light, uv_centered);
    vec4 environmemt = texture(u_environment, uv_centered);
    vec4 uu = texture(u_light, uv_centered+ vec2(0. * offset.x, 1. * offset.y));
    vec4 ru = texture(u_light, uv_centered+ vec2(1. * offset.x, 1. * offset.y));

    vec4 rr = texture(u_light, uv_centered+ vec2(1. * offset.x, 0. * offset.y));
    vec4 rd = texture(u_light, uv_centered+ vec2(1. * offset.x, -1. * offset.y));

    vec4 dd = texture(u_light, uv_centered+ vec2(0. * offset.x, -1. * offset.y));
    vec4 ld = texture(u_light, uv_centered+ vec2(-1. * offset.x, -1. * offset.y));

    vec4 ll = texture(u_light, uv_centered+ vec2(-1. * offset.x, 0. * offset.y));
    vec4 lu = texture(u_light, uv_centered+ vec2(-1. * offset.x, 1. * offset.y));

    vec4 df_dx_l = (center - ll) / offset.x;
    vec4 df_dx_r = (rr - center) / offset.x;
    vec4 df_dy_d = (center - dd) / offset.y;
    vec4 df_dy_u = (uu - center) / offset.y;

    vec4 ddf_dx2 = (df_dx_r - df_dx_l) / offset.x;
    vec4 ddf_dy2 = (df_dy_u - df_dy_d) / offset.y;

    vec4 absorption = (1. - step(0.5, environmemt.r))*center*u_absorptivity;
    vec4 df_dt = (ddf_dx2 + ddf_dy2) * u_diffusivity - absorption;
    vec4 result = center + df_dt * u_dt;
    vec3 above_cutoff = step(u_cutoff, result.rgb);
    FragColor = vec4(max(above_cutoff*result.rgb, vec3(0.)), 1.f);
}
