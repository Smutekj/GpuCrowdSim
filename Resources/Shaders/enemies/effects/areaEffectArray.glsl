#ifndef AREA_EFFECT_ARRAY_H
#define AREA_EFFECT_ARRAY_H

#include "../commonBindings.h"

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


#endif // AREA_EFFECT_ARRAY_H