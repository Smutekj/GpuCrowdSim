#ifndef ENTITY_H
#define ENTITY_H

#include "enemies/commonBindings.h"

struct Entity
{
    vec2 pos;
    vec2 vel;
    vec2 orient;
    vec2 scale;

    uint generation;
    uint next_list_item;
};

//! buffer that maps CPU assigned index to the gpu assigned
//! CPU created entities can die only on CPU!!!
layout(std430, binding = CPU_ENTITY_MAPPING_BUFFER_BINDING) buffer CPUEntities{
   uint alive_cpu_entities_count; 
   uint gpu_entity_ids[];
};


layout(std430, binding = ENTITY_ARRAY_BUFFER_BINDING) buffer EntityPool{
    uint entity_freelist_head;
    uint entity_alive_count;
    uint entity_max_alive_count;
    uint entity_capacity;
    Entity entities[];
};

struct EntityId
{
    uint generation; 
    uint id; 
};

EntityId decodeId(uint entity_id)
{
    EntityId id; 
    id.generation = bitfieldExtract(entity_id, 24, 8);
    id.id = bitfieldExtract(entity_id, 0, 24);
    return id;
}

uint encodeId(EntityId id)
{
    return (id.generation << 24) | id.id;
}

uint popEntityFreelist()
{
    uint old_head = atomicAdd(entity_freelist_head, 0); // atomic read
    while (old_head != NULL_ENTITY_ID)
    {
        uint next_head = entities[old_head].next_list_item;
        uint prev = atomicCompSwap(entity_freelist_head, old_head, next_head);
        if (prev == old_head)
        {
            return old_head; // success, we own this slot
        }
        old_head = prev; // someone else won, retry with the new head
    }
    return NULL_ENTITY_ID;
}

void pushEntityFreelist(uint id)
{
    while (true)
    {
        uint old_head = atomicAdd(entity_freelist_head, 0);
        entities[id].next_list_item = old_head;
        uint prev = atomicCompSwap(entity_freelist_head, old_head, id);
        if (prev == old_head)
        {
            return;
        }
        old_head = prev;
    }
}

EntityId insertEntity()
{
    //! we take id from freelist and push the entity_id to the end of the entity-id-vector 
    uint new_id = popEntityFreelist();
    
    if(new_id == NULL_ENTITY_ID)
    {
        new_id = atomicAdd(entity_max_alive_count, 1);
    }  

    entities[new_id].next_list_item = NULL_ENTITY_ID;
    atomicAdd(entity_alive_count, 1);
    
    EntityId id;
    id.id = new_id;
    id.generation = entities[new_id].generation;
    return id;
}

void eraseEntity(uint entity_id) 
{
    uint index = decodeId(entity_id).id;
    uint generation = decodeId(entity_id).generation;
    if(generation != entities[index].generation)
    {
        //! entity has already been erased
        return;
    }

    //! wrap generation at 255 to fit into 1 byte
    if(entities[index].generation == 255)
    {
        entities[index].generation = 0;
    }else
    {
        entities[index].generation += 1;
    }
    pushEntityFreelist(index);
    atomicAdd(entity_alive_count, -1);
}

void cpuEntityInserted(uint cpu_entity_id)
{
    EntityId new_id = insertEntity();
    gpu_entity_ids[cpu_entity_id] = new_id.id;
}

void cpuEntityErased(uint cpu_entity_id)
{
    uint entity_id = gpu_entity_ids[cpu_entity_id];
    eraseEntity(entity_id);
}


#endif //ENTITY_H