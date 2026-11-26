#version 460

precision highp float;

#include "render/renderComp.glsl"
#include "lygia/generative/random.glsl"
#include "lygia/generative/snoise.glsl"

#line 8 0

in vec2 v_resolution;
in vec2 v_uv; 
in flat float v_anim_t;
in flat float v_outline_width;
in flat float v_smooth_width;
in flat vec4 v_fill_color;
in flat vec4 v_outline_color;
in flat ShapeCompressed v_shape1;
in flat ShapeCompressed v_shape2;

out vec4 FragColor;

uniform sampler2D u_texture;
uniform float u_time;

vec4 makeShape(float sdf, float outline_width, float smooth_width)
{
    float shape = 1. - smoothstep(-smooth_width/2. - outline_width/2., smooth_width/2.f - outline_width/2., sdf);
    float outline_shape = smoothstep(-smooth_width/2. - outline_width, smooth_width/2.f - outline_width, sdf) - 
                          smoothstep(-smooth_width/2. - 0., smooth_width/2.f - 0., sdf);
    float combined_shape = min(1., shape + outline_shape); 
    return vec4(shape, outline_shape, combined_shape, sdf);
}

float hash11(float n)
{
    return fract(sin(n * 127.1) * 43758.5453);
}

float sdCircle(in vec2 p, in vec2 pos, in float radius)
{
    return distance(p, pos) - radius;
}

float sdBlob(in vec2 p, in float radius)
{
    float freq = 1.5;
    // radius = radius * (1. + 0.1 * snoise(p * 10. - vec2(u_time*freq, 0.)));
    float angle = atan(p.y, p.x);
    float a = 0.2*snoise(vec2(1.5*sin(angle*1.), u_time*freq));
    float b = 0.1*snoise(vec2(1.*cos(angle*2.), 0.5151*u_time*freq));
    radius = radius * (1. + a *  sin(angle*3) + b*cos(angle*7));

    return distance(p, vec2(0.)) - radius;
}

float sdTriangle( in vec2 p, in vec2 p0, in vec2 p1, in vec2 p2 )
{
    vec2 e0 = p1-p0, e1 = p2-p1, e2 = p0-p2;
    vec2 v0 = p -p0, v1 = p -p1, v2 = p -p2;
    vec2 pq0 = v0 - e0*clamp( dot(v0,e0)/dot(e0,e0), 0.0, 1.0 );
    vec2 pq1 = v1 - e1*clamp( dot(v1,e1)/dot(e1,e1), 0.0, 1.0 );
    vec2 pq2 = v2 - e2*clamp( dot(v2,e2)/dot(e2,e2), 0.0, 1.0 );
    float s = sign( e0.x*e2.y - e0.y*e2.x );
    vec2 d = min(min(vec2(dot(pq0,pq0), s*(v0.x*e0.y-v0.y*e0.x)),
                     vec2(dot(pq1,pq1), s*(v1.x*e1.y-v1.y*e1.x))),
                     vec2(dot(pq2,pq2), s*(v2.x*e2.y-v2.y*e2.x)));
    return -sqrt(d.x)*sign(d.y);
}
float sdTriangleIsosceles( in vec2 p, in vec2 q, float corner_radius)
{
	return sdTriangle(p, vec2(-q.x/2., -q.y/2.), vec2(-q.x/2., q.y/2.), vec2(q.x/2., 0.)) - corner_radius;
}


float sdRoundedBox(vec2 p, vec2 size, float radius) {
    vec2 d = abs(p) - size + radius;
    return length(max(d, 0.0f)) + min(max(d.x, d.y), 0.0f) - radius;
}
float dot2(vec2 a)
{
    return dot(a, a);
}
float sdHeart( in vec2 p , float scale)
{
    p = p/ scale;
    p.x = abs(p.x);

    if( p.y+p.x>1.0 )
        return sqrt(dot2(p-vec2(0.25,0.75))) - sqrt(2.0)/4.0;
    return sqrt(min(dot2(p-vec2(0.00,1.00)),
                    dot2(p-0.5*max(p.x+p.y,0.0)))) * sign(p.x-p.y);
}
float sdOctogon( in vec2 p, in float r )
{
    const vec3 k = vec3(-0.9238795325, 0.3826834323, 0.4142135623 );
    p = abs(p);
    p -= 2.0*min(dot(vec2( k.x,k.y),p),0.0)*vec2( k.x,k.y);
    p -= 2.0*min(dot(vec2(-k.x,k.y),p),0.0)*vec2(-k.x,k.y);
    p -= vec2(clamp(p.x, -k.z*r, k.z*r), r);
    return length(p)*sign(p.y);
}

float sdCross( in vec2 p, in vec2 b, float r ) 
{
    p = abs(p); p = (p.y>p.x) ? p.yx : p.xy;
    vec2  q = p - b;
    float k = max(q.y,q.x);
    vec2  w = (k>0.0) ? q : vec2(b.y-p.x,-k);
    return sign(k)*length(max(w,0.0)) - r;
}




float sdVCapsule(vec2 p, float h, float r)
{
    p.y -= clamp(p.y, 0., h);
    return length(p) - r;
}

float calculateSdf(in Shape shape, vec2 uv_world)
{
    mat2 rot = { vec2(+cos(shape.angle), sin(shape.angle)), vec2(-sin(shape.angle), cos(shape.angle)) };
    uv_world = rot * uv_world;
    uv_world -= shape.pos * v_resolution;
    vec2 scale_world = v_resolution/2.f * shape.scale;
    float corner_radius_world = shape.corner_radius * 2.*scale_world.y;

    float sdf = 0.;
    switch(shape.type)
    {
        case RECT_SHAPE_TYPE:
            sdf = sdRoundedBox(uv_world, scale_world, corner_radius_world);
            break;
        case TRI_SHAPE_TYPE:
            sdf = sdTriangleIsosceles(uv_world, scale_world, corner_radius_world);
            break;
        case BLOB_SHAPE_TYPE:
            sdf = sdBlob(uv_world, corner_radius_world);
            break;
        case OCTAGON_SHAPE_TYPE:
            sdf = sdOctogon(uv_world, scale_world.x) - corner_radius_world;
            break;
        case HEART_SHAPE_TYPE:
            sdf = sdHeart(uv_world, scale_world.x);
            break;
        case CROSS_SHAPE_TYPE:
            sdf = sdCross(uv_world, scale_world, corner_radius_world);
            break;
    }
    
    return sdf;
}

void main()
{
    vec2 uv = 2.0 * v_uv - vec2(1.0);
    vec2 uv_world = uv * v_resolution/2.f;

    //! get sdfs and mix the shapes
    float sdf1 = calculateSdf(decodeShape(v_shape1), uv_world);
    float sdf2 = calculateSdf(decodeShape(v_shape2), uv_world);
    float sdf = mix(sdf1, sdf2, clamp(v_anim_t, 0., 1.));

    vec4 shape_outline_combined_sdf = makeShape(sdf, v_outline_width, v_smooth_width);
    float shape_in = shape_outline_combined_sdf.x;
    float shape_border =  shape_outline_combined_sdf.y;

    //! color the shape         
    float alpha = v_outline_color.a * shape_border;
    alpha = mix(alpha, v_fill_color.a, shape_in);
    vec3 color = vec3(0.); 
    color = mix(color, v_outline_color.rgb, shape_border);
    color = mix(color, v_fill_color.rgb, shape_in);

    FragColor = vec4(color * alpha , alpha);
}

