#ifndef AREA_EFFECT_H
#define AREA_EFFECT_H

#include "entity.glsl"
#include "../commonBindings.h"


struct AreaEffect
{
    vec2 pos;

    vec2 scale;
    vec2 radius_angle;
    
    float time;
    float lifetime;

    uint status;
    uint type;

    uint team_id;
    uint entity_id;
};

AreaEffect setStatusBit(AreaEffect effect, uint position)
{
    effect.status |= (1 << position);
    return effect;
}
AreaEffect unsetStatusBit(AreaEffect effect, uint position)
{
    effect.status &= (~(1 << position));    
    return effect;
}
bool getStatusBit(AreaEffect effect, uint position)
{
    return (effect.status & (1 << position)) != 0;    
}


layout(std430, binding = NEW_AREA_EFFECTS_BUFFER_BINDING) buffer NewAreaEffects 
{
    uint new_area_effects_count;
    uint area_effects_padding1;
    uint area_effects_padding2;
    uint area_effects_padding3;
    AreaEffect new_area_effects[];
};

layout(std430, binding = ALIVE_IN_BUFFER_BINDING) buffer AreaEffectAliveIn
{
    uint area_effects_alive_in_count;
    uint area_effects_alive_in[];
};
layout(std430, binding = ALIVE_OUT_BUFFER_BINDING) buffer AreaEffectAliveOut
{
    uint area_effects_alive_out_count;
    uint area_effects_alive_out[];
};
layout(std430, binding = AREA_EFFECTS_ARRAY_BUFFER_BINDING) buffer AreaEffectArray
{
    uint area_effects_freelist_head;
    uint area_effects_count;
    uint area_effects_max_count;
    uint area_effects_array_padding;
    AreaEffect area_effects[];
};

uint popAreaEffectFreelist()
{
    uint old_head = atomicAdd(area_effects_freelist_head, 0);
    while (old_head != 0)
    {
        uint next_head = area_effects[old_head].entity_id;
        uint prev = atomicCompSwap(area_effects_freelist_head, old_head, next_head);
        if (prev == old_head)
        {
            return old_head;
        }
        old_head = prev;
    }
    return 0;
}
void pushAreaEffectFreelist(uint id)
{
    while (true)
    {
        uint old_head = atomicAdd(area_effects_freelist_head, 0);
        area_effects[id].entity_id = old_head;
        uint prev = atomicCompSwap(area_effects_freelist_head, old_head, id);
        if (prev == old_head)
        {
            atomicAdd(area_effects_count, -1u);
            return;
        }
        old_head = prev;
    }
}
uint insertAreaEffect(AreaEffect new_value)
{
    uint new_id = popAreaEffectFreelist();
    if (new_id == 0)
    {
        new_id = atomicAdd(area_effects_max_count, 1) + 1;
    }
    area_effects[new_id] = new_value;
    atomicAdd(area_effects_count, 1);

    uint new_count = atomicAdd(area_effects_alive_out_count, 1);
    area_effects_alive_out[new_count] = new_id;
    
    return new_id;
}


#endif // AREA_EFFECT_H