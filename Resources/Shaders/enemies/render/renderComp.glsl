#ifndef RENDERCOMP_H
#define RENDERCOMP_H

#include "entityId.glsl"
#include "getSetMacros.glsl"
#include "commonCombat.h"

struct SpriteComp
{
    vec4 color;
    vec2 pos;
    vec2 scale;
    vec2 orient;

    uint entity_id;
    uint sprite_id;
    
    float time;
    uint data2;
};

struct SpriteVertexAttribute
{
    vec4 color;
    vec2 pos;
    vec2 scale;
    float angle;
    uint sprite_id;
    float time;
};

struct BlobVertexAttributes
{
    vec4 color;
    vec4 outline_color;
    vec2 pos;
    float radius;
    float angle;

    uint status;
    uint motion_state;
    float outline_width;
    float time;
};
struct BeamVertexAttribute 
{
    vec4 color;
    vec4 outline_color;

    vec2 start_pos;
    vec2 end_pos;

    float width;
    float outline_width;
    float time;
    float data;
};
struct TriVertexAttributes
{
    vec4 color;
    vec4 outline_color;

    vec2 world_pos;
    vec2 scale;

    float angle;
    float radius;
    
    uint status;
    float outline_width;
    
    float time;
};

struct RoundedRectVertexAttributes 
{
    vec4 color;
    vec4 outline_color;
    vec2 pos;
    vec2 scale;
    float angle;
    float corner_radius;
    float outline_width;
    float smooth_factor;
};

struct ShapeVertexAttributes 
{
    vec4 color;
    vec4 outline_color;
    vec2 pos;
    vec2 scale;
    vec2 scale2;
    float angle;
    float corner_radius;
    float outline_width;
    float smooth_factor;
    uint value1;
    uint value2;
    uint shape_type;
    uint depth;
};

// struct DrawShapeCompressed
// {
//     vec2 world_pos;
//     vec2 world_scale;
//     uint pos;
//     uint scale;
//     uint color;
//     uint outline_color;

//     uint color_brightness_outline_brightness_type;
//     uint outline_width_smooth_factor;
//     uint angle_corner_radius;
//     uint depth;
// };
// MAKE_GETSET2(DrawShapeCompressed, PosX, pos, 0, 16, -1., 1.);
// MAKE_GETSET2(DrawShapeCompressed, PosY, pos, 16, 16, -1., 1.);
// MAKE_GETSET2(DrawShapeCompressed, ScaleX, scale, 0, 16, -1., 1.);
// MAKE_GETSET2(DrawShapeCompressed, ScaleY, scale, 16, 16, -1., 1.);

// MAKE_GETSET2(DrawShapeCompressed, Brightness, color_brightness_outline_brightness_type, 0, 13, 0., 100.);
// MAKE_GETSET2(DrawShapeCompressed, OutlineBrightness, color_brightness_outline_brightness_type, 13, 13, 0., 100.);
// MAKE_GETSET_UINT(DrawShapeCompressed, Type, color_brightness_outline_brightness_type, 26, 6);

// MAKE_GETSET2(DrawShapeCompressed, OutlineWidth, outline_width_smooth_factor, 0, 16, 0., 1.);
// MAKE_GETSET2(DrawShapeCompressed, SmoothWidth, outline_width_smooth_factor, 16, 16, 0., 1.);
// MAKE_GETSET2(DrawShapeCompressed, Angle, angle_corner_radius, 0, 16, 0., 7.);
// MAKE_GETSET2(DrawShapeCompressed, CornerRadius, angle_corner_radius, 16, 16, 0., 1);

// struct DrawShape 
// {
//     vec2 world_pos;
//     vec2 world_scale;

//     vec2 pos;
//     vec2 scale;

//     vec4 color;
//     vec4 outline_color;

//     float outline_width;
//     float smooth_factor;
//     float angle;
//     float corner_radius;

//     uint type;
//     uint depth;
// };

// DrawShape decodeShape(in DrawShapeCompressed shape)
// {
//     DrawShape out_shape;
//     out_shape.world_pos = shape.world_pos;
//     out_shape.world_scale = shape.world_scale;
//     out_shape.pos = vec2(getPosX(shape), getPosY(shape));
//     out_shape.scale = vec2(getScaleX(shape), getScaleY(shape));
//     out_shape.color = getBrightness(shape) * unpackUnorm4x8(shape.color);
//     out_shape.outline_color = getOutlineBrightness(shape) * unpackUnorm4x8(shape.outline_color);
//     out_shape.outline_width = getOutlineWidth(shape);
//     out_shape.smooth_width = getSmoothWidth(shape);
//     out_shape.angle = getAngle(shape);
//     out_shape.corner_radius = getCornerRadius(shape);
//     out_shape.type = getType(shape);
//     out_shape.depth = shape.depth;
//     return out_shape;
// }

// void setColor(inout Shape shape, vec4 color)
// {
//    shape.color = packUnorm4x8(color);
// }

struct Shape
{
    vec2 pos; 
    vec2 scale; 
    float angle;
    float corner_radius;
    uint data;
    uint type;
};
struct ShapeCompressed
{
    uint pos; 
    uint scale; 
    uint angle_corner_radius_type;
    uint data;
};

MAKE_GETSET2(ShapeCompressed, PosX, pos, 0, 16, -1., 1.);
MAKE_GETSET2(ShapeCompressed, PosY, pos, 16, 16, -1., 1.);
MAKE_GETSET2(ShapeCompressed, ScaleX, scale, 0, 16, -1., 1.);
MAKE_GETSET2(ShapeCompressed, ScaleY, scale, 16, 16, -1., 1.);
MAKE_GETSET2(ShapeCompressed, Angle, angle_corner_radius_type, 0, 16, 0., 7.);
MAKE_GETSET2(ShapeCompressed, CornerRadius, angle_corner_radius_type, 16, 10, 0., 1.);
MAKE_GETSET_UINT(ShapeCompressed, Type, angle_corner_radius_type, 26, 6);

Shape decodeShape(in ShapeCompressed shape)
{
    Shape out_shape;
    out_shape.pos = vec2(getPosX(shape), getPosY(shape));
    out_shape.scale = vec2(getScaleX(shape), getScaleY(shape));
    out_shape.angle = getAngle(shape);
    out_shape.corner_radius = getCornerRadius(shape);
    out_shape.type = getType(shape);
    out_shape.data = shape.data;
    return out_shape;
}

struct ShapeAnimation 
{
    vec4 color;
    vec4 outline_color;

    vec2 pos;
    vec2 scale;

    float angle;
    uint outline_width_smooth_factor;
    float anim_t;
    uint depth;

    ShapeCompressed shape1;
    ShapeCompressed shape2;
};

MAKE_GETSET2(ShapeAnimation, OutlineWidth, outline_width_smooth_factor, 0, 16, 0., 1.);
MAKE_GETSET2(ShapeAnimation, SmoothWidth, outline_width_smooth_factor, 16, 16, 0., 1.);

#define FLAME_TOWER_ANIM_STATE_HIDDEN 0
#define FLAME_TOWER_ANIM_STATE_DEPLOYED 1
#define FLAME_TOWER_ANIM_STATE_SHOOT 2
struct GunTowerVertexAttributes 
{
    vec4 color;
    vec4 outline_color;

    vec2 world_pos;
    vec2 scale;

    float angle;
    float radius;
    
    uint status;
    uint level;
    float outline_width;

    uint prev_anim_state_pair;
    float prev_time;
    uint anim_state_pair;
    float time;
};

struct GunTankVertexAttributes 
{
    vec4 color;
    vec4 outline_color;

    vec2 world_pos;
    vec2 scale;

    float body_angle;
    float head_angle;
    float radius;
    
    uint status;
    uint level;
    float outline_width;

    uint prev_anim_state_pair;
    float prev_time;
    uint anim_state_pair;
    float time;
};


#define ANIMATIONS_COUNT 2
#define MAX_ANIMATION_RECTS_COUNT 200
#define ANIMATIONS_TABLE_UNIFORM_BINDING 10
layout (std140, binding = ANIMATIONS_TABLE_UNIFORM_BINDING) uniform AnimationsTable
{
    uint animations_offsets[ANIMATIONS_COUNT];
    uvec2 texture_size;
    uvec4 texture_rects[MAX_ANIMATION_RECTS_COUNT];
};

vec4 getAnimationRect(uint anim_id, uint frame_id)
{
    uint offset = animations_offsets[anim_id];
    uint rect_count = texture_rects[offset].x;
    uvec4 rect = texture_rects[offset + 1 + frame_id];
    vec4 normalized_rect = {
        float(rect.x) / float(texture_size.x),
        float(rect.y) / float(texture_size.y),
        float(rect.z) / float(texture_size.x),
        float(rect.w) / float(texture_size.y)
    };
    return normalized_rect;
}

vec4 getAnimationRect(uint anim_id, float time, float period)
{
    float frame_time = mod(time, period);
    uint offset = animations_offsets[anim_id];
    float rect_count = texture_rects[offset].x;
    uint frame_id = uint(floor((frame_time / period) * rect_count));
    return getAnimationRect(anim_id, frame_id);
}


uint getDepth(vec2 center_pos, float depth_scale)
{
   return uint(round(center_pos.y*depth_scale + 0.2*center_pos.x*depth_scale)); 
}



#endif // RENDERCOMP_H