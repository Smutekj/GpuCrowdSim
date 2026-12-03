#version 460

precision highp float;

#include "render/renderComp.glsl"
#line 7 0

in vec2 v_resolution;
in vec2 v_uv; 
in vec2 v_tex_coord;
in vec4 v_fill_color;
in vec4 v_outline_color;
in vec2 v_scale;
in vec2 v_scale2;
in float v_corner_radius;
in float v_outline_width;
in float v_smooth_width;
// in flat uint v_value1;
// in flat uint v_value2;
in flat uint v_shape_type;

out vec4 FragColor;

uniform sampler2D u_texture;

vec4 makeShape(float sdf,  float outline_width, float smooth_width)
{
    float shape = 1. - smoothstep(-smooth_width/2. - outline_width/2., smooth_width/2.f - outline_width/2., sdf);
    float outline_shape = smoothstep(-smooth_width/2. - outline_width, smooth_width/2.f - outline_width, sdf) - 
                          smoothstep(-smooth_width/2. - 0., smooth_width/2.f - 0., sdf);
    float combined_shape = min(1., shape + outline_shape); 
    return vec4(shape, outline_shape, combined_shape, sdf);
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
float sdCircle(vec2 p, float radius) {
    return length(p) - radius;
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
    return sign(k)*length(max(w,0.0)) + r;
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

vec4 drawHeart(vec2 uv, vec2 pos, vec2 scale, float angle, float outline_width, float smooth_width, float corner_radius)
{
    mat2 rot = { vec2(+cos(angle), sin(angle)), vec2(-sin(angle), cos(angle)) };
    uv = rot * uv;
    float sdf = sdHeart(uv - pos, scale.x);
    return makeShape(sdf, outline_width, smooth_width);
}

vec4 drawCross(vec2 uv, vec2 pos, vec2 scale, float angle, float outline_width, float smooth_width, float corner_radius)
{
    mat2 rot = { vec2(+cos(angle), sin(angle)), vec2(-sin(angle), cos(angle)) };
    uv = rot * uv;
    float sdf = sdCross(uv - pos, scale, corner_radius);
    return makeShape(sdf, outline_width, smooth_width);
}

vec4 drawOctagon(vec2 uv, vec2 pos, vec2 scale, float angle, float outline_width, float smooth_width, float corner_radius)
{
    mat2 rot = { vec2(+cos(angle), sin(angle)), vec2(-sin(angle), cos(angle)) };
    uv = rot * uv;
    float sdf = sdOctogon(uv - pos, scale.x) - corner_radius;
    return makeShape(sdf, outline_width, smooth_width);
}



float sdPush(vec2 uv, vec2 scale, float corner_radius)
{
    float center = sdRoundedBox(uv, scale, 0.);
    float top = sdCircle(uv - vec2(scale.x*0.8, 0.), scale.y);
    float bot = sdCircle(uv - vec2(-scale.x, 0.), scale.y);

    return min(center, top) - corner_radius;
}

vec4 drawPush(vec2 uv, vec2 pos, vec2 scale, float angle, float outline_width, float smooth_width, float corner_radius)
{
    mat2 rot = { vec2(+cos(angle), sin(angle)), vec2(-sin(angle), cos(angle)) };
    uv = rot * uv;
    float sdf = sdPush(uv - pos, scale, corner_radius);
    return makeShape(sdf, outline_width, smooth_width);
}

float sdVCapsule(vec2 p, float h, float r)
{
    p.y -= clamp(p.y, 0., h);
    return length(p) - r;
}

// p: ground contact point at (0,0), y up. Returns PREMULTIPLIED rgba.
vec4 drawAgent(vec2 p, vec3 col, float r, float h, float ow, float sw)
{
    // body = capsule from ground disc up to top disc
    vec4 b = makeShape(sdVCapsule(p, h, r), ow, sw);
    float k = clamp(p.y / max(h, 1e-4), 0., 1.);
    vec3 body_fill = mix(vec3(0.05), col * 0.6, k);      // dark at ground, lighter up
    vec3 body = mix(vec3(0.), col * 0.3, b.y);
    body = mix(body, body_fill, b.x);

    // top cap = lit disc
    vec2 q = p - vec2(0., h);
    vec4 t = makeShape(length(q) - r, ow, sw);
    float light = 0.9 + 0.3 * dot(q / r, normalize(vec2(-0.4, 0.6)));
    vec3 cap = mix(vec3(0.), col * 0.5, t.y);
    cap = mix(cap, col * light, t.x);

    // cap over body, premultiplied "over"
    float a = t.z + b.z * (1. - t.z);
    vec3  c = cap * t.z + body * b.z * (1. - t.z);
    return vec4(c, a);
}

vec4 drawShape(uint shape_type, vec2 uv_world)
{
    vec4  shape_outline_combined_sdf;
    switch(shape_type)
    {
        case RECT_SHAPE_TYPE:
            shape_outline_combined_sdf = drawRect(uv_world, vec2(0.), v_scale2, 0., v_outline_width, v_smooth_width, v_corner_radius);
            break;
        case TRI_SHAPE_TYPE:
            shape_outline_combined_sdf = drawTri(uv_world, vec2(0.*v_scale2.x/2.f, 0.f), vec2(v_scale2.x, v_scale2.y), 0., v_outline_width, v_smooth_width, v_corner_radius);
            break;
        case OCTAGON_SHAPE_TYPE:
            shape_outline_combined_sdf = drawOctagon(uv_world, vec2(0.), v_scale2, 0., v_outline_width, v_smooth_width, v_corner_radius);
            break;
        case HEART_SHAPE_TYPE:
            shape_outline_combined_sdf = drawHeart(uv_world, vec2(-0.*v_scale.x/2.,-v_scale.y/2.), v_scale, 0., v_outline_width, v_smooth_width, v_corner_radius);
            break;
        case CROSS_SHAPE_TYPE:
            shape_outline_combined_sdf = drawCross(uv_world, vec2(0.f), v_scale2, 0., v_outline_width, v_smooth_width, v_corner_radius);
            break;
        case PUSH_SHAPE_TYPE:
            shape_outline_combined_sdf = drawPush(uv_world, vec2(0.f), v_scale2, 0., v_outline_width, v_smooth_width, v_corner_radius);
            break;
    }
    
    return shape_outline_combined_sdf;
}

void main()
{
    //! deal with sprites separately
    if(v_shape_type == SPRITE_SHAPE_TYPE)
    {
        vec4 sprite_color = texture(u_texture, v_tex_coord);
        vec3 color = v_fill_color.rgb * sprite_color.rgb;
        float alpha = v_fill_color.a * sprite_color.a;
        FragColor = vec4(color * alpha , alpha);
        return;
    }

    
    float border_width = v_outline_width;
    
    vec2 uv = 2.0 * v_uv - vec2(1.0);
    vec2 uv_world = uv * v_resolution/2.f;

    //! get sdfs and mix the shapes
    float sdf = drawShape(v_shape_type, uv_world).w;
    // vec4 sdf2 = drawShape(v_value2, uv_world).x;
    // vec4 sdf = mix(sdf1, sdf2, clamp(float(v_value1)/65536., 0., 1.)) ;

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
