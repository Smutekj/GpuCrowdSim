#version 460

precision highp float;

#include "render/renderComp.glsl"
#line 7 0

in vec2 v_resolution;
in vec2 v_uv; 
in vec4 v_fill_color;
in vec4 v_outline_color;
in vec2 v_scale;
in float v_corner_radius;
in float v_outline_width;
in float v_smooth_width;
in flat uint v_value1;
in flat uint v_value2;
in flat uint v_shape_type;

out vec4 FragColor;

uniform sampler2D u_texture;

vec4 makeShape(float sdf,  float outline_width, float smooth_width)
{
    float shape = 1. - smoothstep(-smooth_width/2. - outline_width, smooth_width/2.f - outline_width, sdf);
    float outline_shape = smoothstep(-smooth_width/2. - outline_width, smooth_width/2.f - outline_width, sdf) - 
                          smoothstep(-smooth_width/2. - 0., smooth_width/2.f - 0., sdf);
    float combined_shape = min(1., shape + outline_shape); 
    return vec4(shape, outline_shape, combined_shape, sdf);
}

float sdTriangleIsosceles( in vec2 p, in vec2 q, float radius)
{
    p.y = abs(p.y);
	vec2 a = p - q*clamp( dot(p,q)/dot(q,q), 0.0, 1.0 );
    vec2 b = p - q*vec2( 1.0, clamp( p.y/q.y, 0.0, 1.0 ) );
    float l1 = dot(a,a);
    float l2 = dot(b,b);
    return  sqrt((l1<l2) ? l1 : l2) - radius;
}
float sdRoundedBox(vec2 p, vec2 size, float radius) {
    vec2 d = abs(p) - size + radius;
    return length(max(d, 0.0f)) + min(max(d.x, d.y), 0.0f) - radius;
}
vec4 drawTri(vec2 uv, vec2 pos, vec2 scale, float angle, float outline_width, float smooth_width, float corner_radius)
{
    mat2 rot = {vec2(+cos(angle), sin(angle)), vec2(-sin(angle), cos(angle))};
    uv = rot * uv;
    float sdf = sdTriangleIsosceles(uv - pos, scale, corner_radius);
    return makeShape(sdf, outline_width, smooth_width);
}
vec4 drawRect(vec2 uv, vec2 pos, vec2 scale, float angle, float outline_width, float smooth_width, float corner_radius)
{
    mat2 rot = { vec2(+cos(angle), sin(angle)), vec2(-sin(angle), cos(angle)) };
    uv = rot * uv;
    float sdf = sdRoundedBox(uv - pos, scale, corner_radius);
    return makeShape(sdf, outline_width, smooth_width);
}

void main()
{
    float border_width = v_outline_width;
    
    vec2 uv = 2.0 * v_uv - vec2(1.0);
    vec2 uv_world = uv * v_resolution/2.f;

    vec4 shape_outline_combined_sdf = vec4(0.);
    switch(v_shape_type)
    {
        case RECT_SHAPE_TYPE:
            shape_outline_combined_sdf = drawRect(uv_world, vec2(0.), v_scale, 0., v_outline_width, v_smooth_width, v_corner_radius);
            break;
        case TRI_SHAPE_TYPE:
            shape_outline_combined_sdf = drawTri(uv_world, vec2(v_scale.x/2.f, 0.f), vec2(-v_scale.x, v_scale.y/2.f), 0., v_outline_width, v_smooth_width, v_corner_radius);
            break;
    }
    float shape_in = shape_outline_combined_sdf.x;
    float shape_border =  shape_outline_combined_sdf.y;
                        
    float alpha = v_outline_color.a * shape_border;
    alpha = mix(alpha, v_fill_color.a, shape_in);
    vec3 color = vec3(0.); 
    color = mix(color, v_outline_color.rgb, shape_border);
    color = mix(color, v_fill_color.rgb, shape_in);
    FragColor = vec4(color * alpha , alpha);
}
