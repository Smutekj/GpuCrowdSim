#ifndef SPAWNER_ARRAY_H
#define SPAWNER_ARRAY_H

#include "spawner.glsl"
#include "commonBindings.h"

uint popSpawnerFreelist()
{
    uint old_head = atomicAdd(spawners_freelist_head, 0u); // atomic read
    while (old_head != NULL_SPAWNER_ID)
    {
        uint next_head = spawners[old_head].alive_count;
        uint prev = atomicCompSwap(spawners_freelist_head, old_head, next_head);
        if (prev == old_head)
        {
            return old_head; // success, we own this slot
        }
        old_head = prev; // someone else won, retry with the new head
    }
    return NULL_SPAWNER_ID;
}

void pushSpawnerFreelist(uint id)
{
    while (true)
    {
        uint old_head = atomicAdd(spawners_freelist_head, 0u);
        spawners[id].alive_count = old_head;
        uint prev = atomicCompSwap(spawners_freelist_head, old_head, id);
        if (prev == old_head)
        {
            return;
        }
        old_head = prev;
    }
}

uint insertSpawner(Spawner new_spawner)
{
    //! we take id from freelist and push the entity_id to the end of the spawner-id-vector 
    uint new_index = popSpawnerFreelist();
    
    if(new_index == NULL_SPAWNER_ID)
    {
        new_index = atomicAdd(spawners_max_count, 1u) + 1u;
    }  

    new_spawner.alive_count = 0u;
    new_spawner.generation = spawners[new_index].generation;
    spawners[new_index] = new_spawner;
    atomicAdd(spawners_count, 1u);
    
    return new_index;
}

#define GENERATION_BIT_COUNT 4
void eraseSpawner(uint id) 
{
    uint index = decodeId(id).id;
    uint gen =  spawners[index].generation;
    const uint max_generation = ((1u << GENERATION_BIT_COUNT) - 1u);
    spawners[index].generation = ((gen == max_generation) ? 0u : gen + 1u);

    pushSpawnerFreelist(index);
    atomicAdd(spawners_count, -1u);
}


#endif //SPAWNER_ARRAY_H