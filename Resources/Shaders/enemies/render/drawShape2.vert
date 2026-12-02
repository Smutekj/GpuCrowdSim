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
    ShapeVertexAttributes shapes[];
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
out vec2 v_tex_coord;
out vec4 v_fill_color;
out vec4 v_outline_color;
out vec2 v_scale;
out vec2 v_scale2;
out float v_corner_radius;
out float v_outline_width;
out float v_smooth_width;
out flat uint v_shape_type;

uniform mat4 u_view_projection;

void main()                                   
{                                     
    uint index = sorted_indices[sorted_indices_count - 1u - gl_InstanceID];
    vec4 a_color = shapes[index].color;
    vec4 a_outline_color = shapes[index].outline_color;
    vec2 a_world_pos = shapes[index].pos;
    vec2 a_scale = shapes[index].scale;
    vec2 a_scale2 = shapes[index].scale2;
    float a_angle = shapes[index].angle;
    float a_corner_radius = shapes[index].corner_radius;
    float a_outline_width = shapes[index].outline_width;
    float a_smooth_width = shapes[index].smooth_factor;
    uint a_value1 = shapes[index].value1;
    uint a_value2 = shapes[index].value2;
    uint a_shape_type = shapes[index].shape_type;
    uint a_depth = shapes[index].depth;
    
    vec2 orient = vec2(cos(a_angle), sin(a_angle));
    
    vec2 scaled_pos = a_scale * a_position;
    vec2 transformed_pos = vec2(orient.x * scaled_pos.x - orient.y * scaled_pos.y,
                                orient.y * scaled_pos.x + orient.x * scaled_pos.y);
    
    gl_Position = u_view_projection * vec4(transformed_pos + a_world_pos, 0.0, 1.0);
    
    vec2 tex_rect_pos = vec2(0.);
    vec2 tex_rect_size = vec2(1.);
    if(a_shape_type == SPRITE_SHAPE_TYPE)
    {
        tex_rect_pos = tex_rects[a_value1].xy;
        tex_rect_size = tex_rects[a_value1].zw;
    }
    
    v_resolution        = vec2(2.f*a_scale);
    v_uv                = a_tex_pos;
    v_tex_coord         = vec2(tex_rect_pos.x + tex_rect_size.x * a_tex_pos.x, 1. - tex_rect_pos.y - tex_rect_size.y * (1.0 - a_tex_pos.y));
    v_fill_color        = a_color;
    v_outline_color     = a_outline_color;   
    v_corner_radius     = a_corner_radius;
    v_outline_width     = a_outline_width;
    v_scale             = a_scale;
    v_scale2            = a_scale2;
    v_smooth_width      = a_smooth_width;
    // v_value1            = a_value1;
    // v_value2            = a_value2;
    v_shape_type        = a_shape_type;
}                                             