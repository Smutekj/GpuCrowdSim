#ifndef RENDERCOMP_H
#define RENDERCOMP_H

#include "entity.glsl"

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

#define RECT_SHAPE_TYPE     0
#define TRI_SHAPE_TYPE      1    // isosceles triangle
#define BLOB_SHAPE_TYPE     2  
#define HEXAGON_SHAPE_TYPE  3
#define OCTAGON_SHAPE_TYPE  4
#define STAR_SHAPE_TYPE     5
#define HEART_SHAPE_TYPE    6
#define CROSS_SHAPE_TYPE    7
#define SPRITE_SHAPE_TYPE   8
#define AGENT_SHAPE_TYPE    9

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