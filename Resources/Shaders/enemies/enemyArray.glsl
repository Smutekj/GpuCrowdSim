#ifndef ENEMY_ARRAY_H
#define ENEMY_ARRAY_H

#include "enemy.glsl"
#include "commonBindings.h"

uint popAgentFreelist()
{
    uint old_head = atomicAdd(agent_freelist_head, 0); // atomic read
    while (old_head != NULL_AGENT_ID)
    {
        uint next_head = agents[old_head].next_list_item;
        uint prev = atomicCompSwap(agent_freelist_head, old_head, next_head);
        if (prev == old_head)
        {
            return old_head; // success, we own this slot
        }
        old_head = prev; // someone else won, retry with the new head
    }
    return NULL_AGENT_ID;
}

void pushAgentFreelist(uint id)
{
    while (true)
    {
        uint old_head = atomicAdd(agent_freelist_head, 0u);
        agents[id].next_list_item = old_head;
        uint prev = atomicCompSwap(agent_freelist_head, old_head, id);
        if (prev == old_head)
        {
            return;
        }
        old_head = prev;
    }
}

uint insertAgent(Agent new_agent)
{
    //! we take id from freelist and push the entity_id to the end of the agent-id-vector 
    uint new_id = popAgentFreelist();
    
    if(new_id == NULL_AGENT_ID)
    {
        new_id = atomicAdd(max_agents_count, 1u) + 1u;
    }  

    new_agent.next_list_item = NULL_AGENT_ID;
    new_agent.generation = agents[new_id].generation;
    agents[new_id] = new_agent;
    
    return new_id;
}

void eraseAgent(uint entity_id) 
{
    uint gen =  agents[entity_id].generation;
    agents[entity_id].generation = ((gen == 255) ? 0 : gen + 1);

    pushAgentFreelist(entity_id);
    atomicAdd(agents_count, -1u);
}


#endif //ENEMY_ARRAY_H