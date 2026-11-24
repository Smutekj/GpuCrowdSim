#ifndef LIGHT_ARRAY_H
#define LIGHT_ARRAY_H

#include "light.glsl"
#define NULL_LIGHT_ID 0

uint popLightFreelist()
{
    uint old_head = atomicAdd(lights_freelist_head, 0);
    while (old_head != NULL_LIGHT_ID)
    {
        uint next_head = lights[old_head].entity_id;
        uint prev = atomicCompSwap(lights_freelist_head, old_head, next_head);
        if (prev == old_head)
        {
            return old_head;
        }
        old_head = prev;
    }
    return NULL_LIGHT_ID;
}
void pushLightFreelist(uint id)
{
    while (true)
    {
        uint old_head = atomicAdd(lights_freelist_head, 0u);
        lights[id].entity_id = old_head;
        uint prev = atomicCompSwap(lights_freelist_head, old_head, id);
        if (prev == old_head)
        {
            return;
        }
        old_head = prev;
    }
}

uint insertLight(Light new_value)
{
    uint new_id = popLightFreelist();
    if (new_id == 0)
    {
        new_id = atomicAdd(lights_max_count, 1u) + 1u;
    }
    
    lights[new_id] = new_value;
    atomicAdd(lights_count, 1u);

    return new_id;
}



#endif // LIGHT_ARRAY_H