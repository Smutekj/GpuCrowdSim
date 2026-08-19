#version 460

precision highp float;

uniform sampler2D u_sprite_atlas;

in vec2 v_resolution;
in vec2 v_tex_coord;
in vec2 v_uv;
in vec4 v_fill_color;
in vec4 v_outline_color;
in float v_corner_radius;
in float v_outline_width;

float sdRoundedBox(vec2 p, vec2 size, float radius) {
    vec2 d = abs(p) - size + radius;
    return length(max(d, 0.0f)) + min(max(d.x, d.y), 0.0f) - radius;
}

out vec4 FragColor;

void main() {
    
    vec4 color = texture(u_sprite_atlas, v_tex_coord);
    
    vec2 uv = vec2((v_uv.x * 2.f - 1.f), (v_uv.y * 2.f - 1.f));
    vec2 uv_world = vec2(uv.x * v_resolution.x / 2.f, uv.y * v_resolution.y / 2.f);
    vec2 size_world = v_resolution / 2.f ;
    
    float sdf = sdRoundedBox(uv_world, size_world, v_corner_radius * min(v_resolution.x, v_resolution.y));
    float shape = 1.f - smoothstep(-v_outline_width, 0.f, sdf);
    float outline = smoothstep(-v_outline_width, - v_outline_width * 0.5f, sdf) - smoothstep(-v_outline_width * 0.5f, 0.0f, sdf);
    
    vec4 result = vec4(v_fill_color.rgb * shape, v_fill_color.a * shape);
    result = mix(result, v_outline_color, outline);
    
    float alpha = color.a * v_fill_color.a;
    FragColor = vec4(v_fill_color.rgb * color.rgb * alpha, alpha); //vec4(shape*v_fill_color.rgb * v_fill_color.a, v_fill_color.a*shape);
}
