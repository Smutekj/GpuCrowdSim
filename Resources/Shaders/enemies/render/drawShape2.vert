#version 460 core 

precision highp float;   

#include "render/renderComp.glsl"
#line 7 0 

layout(location = 0) in vec2 a_position; 
layout(location = 1) in vec2 a_tex_pos; 

layout(std430, binding = 0) readonly buffer Shapes{
    uint shapes_count;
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
out flat uint v_value1;
out flat uint v_value2;
out flat uint v_shape_type;

uniform mat4 u_view_projection;
uniform float u_outline_width = 0.f;

void main()                                   
{                                     
    vec4 a_color = shapes[sorted_indices[gl_InstanceID]].color;
    vec4 a_outline_color = shapes[sorted_indices[gl_InstanceID]].outline_color;
    vec2 a_world_pos = shapes[sorted_indices[gl_InstanceID]].pos;
    vec2 a_scale = shapes[sorted_indices[gl_InstanceID]].scale;
    vec2 a_scale2 = shapes[sorted_indices[gl_InstanceID]].scale2;
    float a_angle = shapes[sorted_indices[gl_InstanceID]].angle;
    float a_corner_radius = shapes[sorted_indices[gl_InstanceID]].corner_radius;
    float a_outline_width = shapes[sorted_indices[gl_InstanceID]].outline_width;
    float a_smooth_width = shapes[sorted_indices[gl_InstanceID]].smooth_factor;
    uint a_value1 = shapes[sorted_indices[gl_InstanceID]].value1;
    uint a_value2 = shapes[sorted_indices[gl_InstanceID]].value2;
    uint a_shape_type = shapes[sorted_indices[gl_InstanceID]].shape_type;
    uint a_depth = shapes[sorted_indices[gl_InstanceID]].depth;
    
    vec2 orient = vec2(cos(a_angle), sin(a_angle));
    
    vec2 scaled_pos = a_scale * a_position;
    vec2 transformed_pos = vec2(orient.x * scaled_pos.x - orient.y * scaled_pos.y,
                                orient.y * scaled_pos.x + orient.x * scaled_pos.y);
    
    gl_Position = u_view_projection * vec4(transformed_pos + a_world_pos, 0.0, 1.0);
    
    vec2 tex_rect_pos = tex_rects[a_value1].xy;
    vec2 tex_rect_size = tex_rects[a_value1].zw;
    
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
    v_value1            = a_value1;
    v_value2            = a_value2;
    v_shape_type        = a_shape_type;
}                                             