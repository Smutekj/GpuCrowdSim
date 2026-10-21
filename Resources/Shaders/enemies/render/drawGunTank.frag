#version 460

#include "lygia/animation/easing.glsl"

#line 6 0
precision highp float;

in vec2 v_resolution;
in vec2 v_uv; 
in vec4 v_fill_color;
in vec4 v_outline_color;
in vec2 v_scale;
in float v_corner_radius;
in float v_outline_width;
in float v_time;
in float v_head_angle;
in flat uint v_status;

out vec4 FragColor;

uniform float u_time;

uniform sampler2D u_texture;


float sdRoundBox( in vec2 p, in vec2 b, in vec4 r ) 
{
    vec2 qx = vec2(-p.x, -p.y)-b+r.x;
    vec2 qy = vec2( p.x, -p.y)-b+r.y;
    vec2 qz = vec2(-p.x,  p.y)-b+r.z;
    vec2 qw = vec2( p.x,  p.y)-b+r.w;
    float rx = min(max(qx.x,qx.y),0.0) + length(max(qx,0.0)) - r.x;
    float ry = min(max(qy.x,qy.y),0.0) + length(max(qy,0.0)) - r.y;
    float rz = min(max(qz.x,qz.y),0.0) + length(max(qz,0.0)) - r.z;
    float rw = min(max(qw.x,qw.y),0.0) + length(max(qw,0.0)) - r.w;
    return max(max(rx, ry), max(rz, rw));
}


// p, b, r as above.
// t.x = thickness left
// t.y = thickness top
// t.z = thickness right
// t.w = thickness bottom

float sdRoundBoxWithThickness( in vec2 p, in vec2 b, in vec4 r, in vec4 t )
{
    vec2 o  = 0.5*(t.xy - t.zw);
    vec2 b1 = b - 0.5*(t.xy + t.zw);
    vec4 ra = r - vec4(t.x, t.z, t.x, t.z);
    vec4 rb = r - vec4(t.y, t.y, t.w, t.w);
    vec4 r1 = max(ra, rb);

	float d0 =  sdRoundBox( p, b, r );
	float d1 =  sdRoundBox( p - o, b1, r1 );
    return max(d0, -d1);
}

struct Rectangle
{
    vec4 corner_radii;
    vec2 pos;
    vec2 scale;
    float angle;
    float outline_width;
    float smooth_width;
    float outline_smooth_width;
};

vec4 draw(vec2 uv, Rectangle rect)
{
    mat2 rot = {
        vec2(+cos(rect.angle), sin(rect.angle)),
        vec2(-sin(rect.angle), cos(rect.angle))
    };
    uv = rot * uv;
    float sdf = sdRoundBox(uv - rect.pos, rect.scale, rect.corner_radii);
    float shape = 1. - smoothstep(-rect.smooth_width/2. - rect.outline_width, rect.smooth_width/2.f - rect.outline_width, sdf);
    float outline_shape = smoothstep(-rect.outline_smooth_width/2. - rect.outline_width, rect.outline_smooth_width/2.f - rect.outline_width, sdf) - 
                          smoothstep(-rect.outline_smooth_width/2. - 0., rect.outline_smooth_width/2.f - 0., sdf);
    float combined_shape = min(1., shape + outline_shape); 
    return vec4(shape, outline_shape, combined_shape, sdf);
}

Rectangle interpolateBody(in Rectangle start, in Rectangle end, float x)
{
    Rectangle result;
    x = clamp(0., 1., x);
    if (x > 0.3)
    {
        x -= 0.3;
         result.pos = mix(start.pos, end.pos, linearIn(x/0.7));
        return result;
    }
    result.pos = mix(start.pos, end.pos, exponentialIn(x/0.3));
    return result;
}

float rect(float x, float start, float end)
{
    return step(start, x) - step(end,x);
}

void main()
{

    vec2 uv = 2.*v_uv - 1.0;
    uv = vec2(uv.y, uv.x);
    float moving = float(v_status == 1);
    float x_belts = -fract(moving * u_time / 2.f);

    float belt_separation = 0.8;
    float belt_displacement_y = -0.02;
    float body_y_displacement = -0.1;
    vec2 belt_scale = vec2(0.15, 0.6);
    vec2 body_scale = vec2(0.5, 0.7);
    vec2 canon_scale = vec2(0.1, 0.5);

    float anim_time = v_scale.x;
    float anim_displacement_front = mix(-0., -0.15, exponentialIn(anim_time/0.2));
    float anim_displacement_back = mix(-0.15, -0., (anim_time - 0.2)/0.5);
    float anim_displacement = anim_displacement_front* rect(anim_time, 0., 0.2) + anim_displacement_back* rect(anim_time, 0.2, 0.5);

    vec2 canon_displacement = vec2(0., anim_displacement + canon_scale.y/2.+0.2);

    Rectangle body;
    body.pos = vec2(0, -0.15);
    body.scale = vec2(0.45, 0.55);
    body.angle = v_head_angle;
    body.outline_width = 0.1;;
    body.smooth_width = 0.02;
    body.outline_smooth_width = 0.1;
    body.corner_radii = vec4(0.15);
    vec4 body_draw = draw(uv, body);
    float body_shape = body_draw.x;
    float body_outline_shape = body_draw.y;
    float all_body = body_draw.z;
    float body_sdf = body_draw.w;

    float belt_sdf_left = sdRoundBox( uv - vec2(-belt_separation/2., belt_displacement_y), belt_scale, vec4(0.1));
    float belt_sdf_right = sdRoundBox( uv - vec2(+belt_separation/2., belt_displacement_y), belt_scale, vec4(0.1));
    float belt_sdf = min(belt_sdf_left, belt_sdf_right);
    float belt_shape = 1. - step(0., belt_sdf);

    mat2 head_rotation = mat2(  vec2(cos(v_head_angle), sin(v_head_angle)), 
                                vec2(-sin(v_head_angle), cos(v_head_angle))
                            );
    vec2 uv_head = head_rotation * uv;
    // float body_sdf = sdRoundBox( uv_head - vec2(+0., body_y_displacement), body_scale, vec4(0.1));
    // float body_shape = 1. - step(0., body_sdf);
    
    float canon_sdf = sdRoundBox( uv_head - canon_displacement, canon_scale, vec4(0.1));
    float canon_shape = 1. - step(0., canon_sdf);

    float outline_sdf = min(belt_sdf, min(canon_sdf, body_sdf));
    float outline_shape = 1. - step(0., outline_sdf);

    float belt_segment_displacement = 0.2;
    vec2 uv_belt = vec2(uv.x, fract((uv.y + x_belts) / belt_segment_displacement));
    float sdf_belt = sdRoundBox(uv_belt, vec2(2.,belt_segment_displacement), vec4(0.01));
    float belt = (1. - step(0., sdf_belt))*belt_shape;

    float all_sdf = min(body_sdf, min(canon_sdf, belt_sdf));
    float alpha = 1. - smoothstep(-0.05, 0.05, all_sdf);

    vec3 col = vec3(0);
    col = mix(vec3(0.5), vec3(0.), belt_shape);
    col = mix(col, vec3(0.3), belt);
    col = mix(col, vec3(0.6,0.6,0.6), canon_shape);
    col = mix(col, vec3(0,0.3,0.8), body_shape);
    col = mix(col, vec3(0,1.1,5.), body_outline_shape);

	FragColor = vec4(col*alpha, alpha);
}