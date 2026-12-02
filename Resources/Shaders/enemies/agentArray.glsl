#ifndef AGENT_ARRAY_H
#define AGENT_ARRAY_H

#include "agent.glsl"
#include "commonBindings.h"

uint popAgentFreelist()
{
    uint new_slot = atomicAdd(agents_free_count, 1u);
    atomicMax(agents_max_count, new_slot+1u);
    return agents_free[new_slot];

    // uint old_head = atomicAdd(agents_freelist_head, 0u); // atomic read
    // while (old_head != NULL_AGENT_ID)
    // {
    //     uint next_head = agents[old_head].next_list_item;
    //     uint prev = atomicCompSwap(agents_freelist_head, old_head, next_head);
    //     if (prev == old_head)
    //     {
    //         return old_head; // success, we own this slot
    //     }
    //     old_head = prev; // someone else won, retry with the new head
    // }
    // return NULL_AGENT_ID;
}

void pushAgentFreelist(uint id)
{
    uint new_slot = atomicAdd(agents_free_count, -1u);
    agents_free[new_slot - 1u] = id;
    return;
    // while (true)
    // {
    //     uint old_head = atomicAdd(agents_freelist_head, 0u);
    //     agents[id].next_list_item = old_head;
    //     uint prev = atomicCompSwap(agents_freelist_head, old_head, id);
    //     if (prev == old_head)
    //     {
    //         return;
    //     }
    //     old_head = prev;
    // }
}

uint insertAgent(Agent new_agent)
{
    //! we take id from freelist and push the entity_id to the end of the agent-id-vector 
    uint new_id = popAgentFreelist();
    
    if(new_id == NULL_AGENT_ID)
    {
        new_id = atomicAdd(agents_max_count, 1u) + 1u;
    }  

    new_agent.next_list_item = NULL_AGENT_ID;
    setGeneration(new_agent, getGeneration(agents[new_id]));
    agents[new_id] = new_agent;
     
    return new_id;
}

void eraseAgent(uint agent_index) 
{
    agent_index = decodeId(agent_index).id;

    uint generation =  getGeneration(agents[agent_index]);
    const uint max_generation = (1u << AGENT_GENERATION_BIT_COUNT) - 1u;
    uint new_generation = ((generation == max_generation) ? 0u : generation + 1u);
    
    setGeneration(agents[agent_index], new_generation);

    pushAgentFreelist(agent_index);
    atomicAdd(agents_count, -1u);
}


#endif //AGENT_ARRAY_H