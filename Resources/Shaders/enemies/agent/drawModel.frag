#version 460

precision highp float;

in vec2 v_resolution;
in vec2 v_tex_coord;
in vec4 v_fill_color;
in vec3 v_world_pos;
in vec3 v_normal;

out vec4 FragColor;

uniform vec3  u_sun_pos;      
uniform vec3  u_sun_color;     
uniform float u_sun_intensity; 
uniform vec3  u_ambient;      
uniform float u_emissive;     

void main() {
    vec3 n = normalize(v_normal);
    vec3 l = normalize(u_sun_pos - v_world_pos);

    float n_dot_l = max(dot(n, l), 0.0);

    vec3 light = u_ambient + u_sun_color * u_sun_intensity * n_dot_l;

    vec3 rgb = mix(v_fill_color.rgb * light, v_fill_color.rgb, u_emissive);
    // FragColor = vec4(rgb * v_fill_color.a, v_fill_color.a);
    FragColor = vec4(light.xyz*v_fill_color.rgb, v_fill_color.a);
}