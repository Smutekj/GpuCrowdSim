#ifndef ENEMY_H
#define ENEMY_H

#include "commonBindings.h"

struct Agent{
    vec2 pos;
    vec2 vel;
    vec2 orient;

    vec2 nav_pos;

    uint target_id;
    
    uint status;
    uint motion_state;
    uint team_id;
    
    float radius;
    float health;
    float action_time;

    uint id; 
    uint next_list_item;
};


layout(std430, binding = AGENTS_ARRAY_BUFFER_BINDING)buffer AgentsArray{
    uint agent_freelist_head;
    uint agents_count;
    uint max_agents_count; 
    Agent agents[];
};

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
        uint old_head = atomicAdd(agent_freelist_head, 0);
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
        new_id = atomicAdd(max_agents_count, 1);
    }  

    new_agent.next_list_item = NULL_AGENT_ID;
    agents[new_id] = new_agent;
    atomicAdd(agents_count, 1);
    
    return new_id;
}


void setStatusBit(uint entity_id, uint bit_position)
{
    agents[entity_id].status = agents[entity_id].status | (1 << bit_position);
}

void unsetStatusBit(uint entity_id, uint bit_position)
{
    agents[entity_id].status = agents[entity_id].status & (~(1 << bit_position));
}

bool getStatusBit(uint entity_id, uint bit_position)
{
    return ((agents[entity_id].status >> bit_position) & 1) == 1;
}

#endif //ENEMY_H