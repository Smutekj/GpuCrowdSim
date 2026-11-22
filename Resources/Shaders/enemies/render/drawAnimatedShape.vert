#version 460 

precision highp float;   

#include "render/renderComp.glsl"
#line 7 0 

layout(location = 0) in vec2 a_position; 
layout(location = 1) in vec2 a_tex_pos; 

layout(std430, binding = 0) readonly buffer Shapes{
    uint shapes_count;
    uint shapes_padding1;
    uint shapes_padding2;
    uint shapes_padding3;
    ShapeAnimation shapes[];
};

layout(std430, binding = 1) readonly buffer SortedIndices{
    uint sorted_indices_count;
    uint sorted_indices[];
};

#define SPRITE_ATLAS_COUNT 10
layout(std140, binding = 0) uniform SpriteAtlas
{
    vec4 tex_rects[SPRITE_ATLAS_COUNT];
};

out vec2 v_resolution;
out vec2 v_uv; 
out flat float v_anim_t;
out flat float v_outline_width;
out flat float v_smooth_width;
out flat vec4 v_fill_color;
out flat vec4 v_outline_color;
out flat ShapeCompressed v_shape1;
out flat ShapeCompressed v_shape2;

uniform mat4 u_view_projection;

void main()                                   
{                                     
    uint index = sorted_indices[sorted_indices_count - 1u - gl_InstanceID];
    vec2 a_scale                = shapes[index].scale;
    vec2 a_world_pos            = shapes[index].pos;
    float a_angle               = shapes[index].angle;
    float a_anim_t              = shapes[index].anim_t;
    vec4 a_fill_color           = shapes[index].color;
    vec4 a_outline_color        = shapes[index].outline_color;
    ShapeCompressed a_shape1    = shapes[index].shape1;
    ShapeCompressed a_shape2    = shapes[index].shape2;
    
    vec2 orient = vec2(cos(a_angle), sin(a_angle));
    
    vec2 scaled_pos = a_scale * a_position;
    vec2 transformed_pos = vec2(orient.x * scaled_pos.x - orient.y * scaled_pos.y,
                                orient.y * scaled_pos.x + orient.x * scaled_pos.y);
    
    gl_Position = u_view_projection * vec4(transformed_pos + a_world_pos, 0.0, 1.0);
    
    v_resolution        = vec2(2.f*a_scale);
    v_uv                = a_tex_pos;

    v_fill_color        = a_fill_color;
    v_outline_color     = a_outline_color;
    v_outline_width     = getOutlineWidth(shapes[index]);
    v_smooth_width      = getSmoothWidth(shapes[index]);
    v_anim_t            = a_anim_t;

    v_shape1            = a_shape1;
    v_shape2            = a_shape2;
}                                             