#version 460 

precision highp float;

in vec2 v_resolution;
in vec2 v_tex_coord;
in vec2 v_uv;
in vec4 v_fill_color;

uniform float u_time;
uniform sampler2D u_atlas;

float sdCircle(vec2 p, vec2 center, float radius) {
    return distance(p, center) - radius;
}

out vec4 FragColor;

void main() {
    vec4 sprite = vec4(vec3(0.7), 0.3);

    vec2 uv = vec2((v_uv.x * 2.f - 1.f), (v_uv.y * 2.f - 1.f));
    vec2 uv_world = vec2(uv.x * v_resolution.x / 2.f, uv.y * v_resolution.y / 2.f);
    vec2 size_world = v_resolution / 2.f;
    
    float sdf = sdCircle(uv_world, vec2(0.), size_world.x);
    float shape = 1. - smoothstep(-v_resolution.x/20., 0., sdf);
    float width = v_resolution.x/40.;
    float smooth_width = width/4.f;
    float inside = 1. - smoothstep(-smooth_width,0., sdf);
    float outline = smoothstep(-width, -width + smooth_width/2., sdf) - smoothstep(-smooth_width/2.,0., sdf);
    
    vec3 color = mix(sprite.rgb, sprite.rgb*1.3, outline) ;
    float alpha = sprite.a * inside;
    alpha = mix(alpha, 0.9, outline);

    FragColor = vec4(color * alpha, alpha);
}