#version 460 

precision highp float;

in vec2 v_world_pos;
in vec2 v_uv;

uniform sampler2D u_scene;
uniform sampler2DShadow u_shadows;

uniform vec4 u_ambient_light = vec4(0.01, 0.05, 0.05, 1.);
uniform float u_light_hardness = 0.02;
uniform float u_light_shininess = 1.05;

out vec4 FragColor;

uniform mat4 u_view_projection;

void main() {

    vec4 scene_color = texture(u_scene, v_uv);
    vec4 depth = texture(u_depth, v_uv);

    vec4 fragment_light_depth = u_view_projection * vec4(v_world_pos, 0., 1);

    // FragColor = vec4(scene_color *, u_light_shininess * light.r);
}
