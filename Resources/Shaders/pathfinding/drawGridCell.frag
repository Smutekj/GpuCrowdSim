#version 460 

precision highp float;

in vec2 v_resolution;
in vec2 v_uv;
in vec2 v_dir;
in vec4 v_fill_color;
in float v_corner_radius;
in float v_outline_width;

uniform float u_time;

float sdRoundedBox(vec2 p, vec2 size, float radius) {
    vec2 d = abs(p) - size + radius;
    return length(max(d, 0.0f)) + min(max(d.x, d.y), 0.0f) - radius;
}

float sdOrientedBox( in vec2 p, in vec2 a, in vec2 b, float thickness )
{
    float l = length(b-a);
    vec2  d = (b-a)/l;
    vec2  q = (p-(a+b)*0.5);
          q = mat2(d.x,-d.y,d.y,d.x)*q;
          q = abs(q)-vec2(l,thickness)*0.5;
    return length(max(q,0.0)) + min(max(q.x,q.y),0.0);    
}

float sdCircle(in vec2 p, in vec2 center, float radius)
{
    return distance(p, center) - radius;
}

#define saturate(V) clamp(V, 0.0, 1.0)
vec3 hue2rgb(const in float hue) {
    float R = abs(hue * 6.0 - 3.0) - 1.0;
    float G = 2.0 - abs(hue * 6.0 - 2.0);
    float B = 2.0 - abs(hue * 6.0 - 4.0);
    return saturate(vec3(R,G,B));
}
vec3 hsv2rgb(const in vec3 hsv) { return ((hue2rgb(hsv.x) - 1.0) * hsv.y + 1.0) * hsv.z; }
vec4 hsv2rgb(const in vec4 hsv) { return vec4(hsv2rgb(hsv.rgb), hsv.a); }

out vec4 FragColor;

const float PI_F = 3.141582f;
void main() {
    vec4 v_outline_color = v_fill_color;
    

    vec2 uv = vec2((v_uv.x * 2.f - 1.f), (v_uv.y * 2.f - 1.f));
    vec2 uv_world = vec2(uv.x * v_resolution.x / 2.f, uv.y * v_resolution.y / 2.f);
    vec2 size_world = v_resolution / 2.f;

    float arrow_sdf = sdOrientedBox(uv_world, vec2(0.), v_dir * v_resolution.y/2.5f, v_resolution.y/10.f);
    float shaft_sdf= sdCircle(uv_world, v_dir*v_resolution.y/3.f, v_resolution.y/10.f);
    arrow_sdf = min(shaft_sdf, arrow_sdf);
    float arrow_shape = 1.f - smoothstep(-v_resolution.y/500.f, v_resolution.y/500.f, arrow_sdf);

    float sdf = sdRoundedBox(uv_world, size_world, v_corner_radius * v_resolution.y);
    float shape = 1.f - smoothstep(-v_outline_width, -v_outline_width * 0.5f, sdf);
    float outline = smoothstep(-v_outline_width, -v_outline_width * 0.3f, sdf) - smoothstep(-v_outline_width * 0.7f, 0.0f, sdf);
    vec4 result = vec4(v_fill_color.rgb * v_fill_color.a , v_fill_color.a );
    
    float angle_normalized = (atan(v_dir.y, v_dir.x) + PI_F/2.)/PI_F;
    vec3 hsv = vec3(angle_normalized, 1., 1.);
    vec4 arrow_color = vec4(hsv2rgb(hsv), 1.);
    result = mix(result, vec4(0,1,0,1), outline);
    result = mix(result, arrow_color, arrow_shape);
    FragColor = result * arrow_shape;
}