#ifndef RENDERCOMP_H
#define RENDERCOMP_H

#include "entity.glsl"

#define CIRCLE_EFFECT_DIES_WITH_PARENT 4
#define CIRCLE_EFFECT_RADIUS_GROWS 5

struct CircleEffectComp 
{
    vec2 pos;
    vec2 scale;
    vec2 orient;

    float radius;
    float max_radius;
    uint entity_id;
    
    float time;
    uint status;
    uint type;
};


// MAKE_POOLED_COMPONENT(SpriteComp, sprite_comp, data2, SPRITE_COMP_BUFFER_BINDING, uint) 
    
layout(std430, binding = SPRITE_COMPS_ARRAY_BUFFER_BINDING) buffer SpriteCompArray
{
    uint sprite_comps_freelist_head;
    uint sprite_comps_count;
    uint sprite_comps_max_count;
    SpriteComp sprite_comps[];
};

layout(std430, binding = SPRITES_ALIVE_IN_BUFFER_BINDING) buffer SpriteCompAliveIn
{
    uint sprite_comps_alive_in_count;
    uint sprite_comps_alive_in[];
};
layout(std430, binding = SPRITES_ALIVE_OUT_BUFFER_BINDING) buffer SpriteCompAliveOut
{
    uint sprite_comps_alive_out_count;
    uint sprite_comps_alive_out[];
};       
uint popSpriteCompFreelist()
{
    uint old_head = atomicAdd(sprite_comps_freelist_head, 0);
    while (old_head != 0)
    {
        uint next_head = sprite_comps[old_head].data2;
        uint prev = atomicCompSwap(sprite_comps_freelist_head, old_head, next_head);
        if (prev == old_head)
        {
            return old_head;
        }
        old_head = prev;
    }
    return 0;
}
void pushSpriteCompFreelist(uint id)
{
    while (true)
    {
        uint old_head = atomicAdd(sprite_comps_freelist_head, 0);
        sprite_comps[id].data2 = old_head;
        uint prev = atomicCompSwap(sprite_comps_freelist_head, old_head, id);
        if (prev == old_head)
        {
            return;
        }
        old_head = prev;
    }
}

uint insertSpriteComp(SpriteComp new_value)
{
    uint new_id = popSpriteCompFreelist();
    if (new_id == 0)
    {
        new_id = atomicAdd(sprite_comps_max_count, 1) + 1;
    }
    sprite_comps[new_id] = new_value;
    atomicAdd(sprite_comps_count, 1);

    uint new_count = atomicAdd(sprite_comps_alive_in_count, 1);
    sprite_comps_alive_in[new_count] = new_id;
    return new_id;
}



#endif // RENDERCOMP_H