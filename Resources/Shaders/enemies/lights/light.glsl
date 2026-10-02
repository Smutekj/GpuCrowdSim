#ifndef LIGHT_COMP_H
#define LIGHT_COMP_H

#include "entity.glsl"

struct Light
{
    vec4 color;
    vec2 pos;

    float radius;
    uint entity_id;
};

layout(std430, binding = LIGHTS_ARRAY_BUFFER_BINDING) buffer LightArray
{
    uint lights_freelist_head;
    uint lights_count;
    uint lights_max_count;
    uint lights_padding1;
    Light lights[];
};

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



#endif // LIGHT_COMP_H