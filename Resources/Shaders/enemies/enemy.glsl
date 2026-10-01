#ifndef ENEMY_H
#define ENEMY_H

#include "entity.glsl"
#include "commonBindings.h"

#define DEAD_GENERATION 4294967295

struct Agent{
    vec2 pos;
    vec2 vel;
    vec2 orient;

    vec2 nav_pos;
    
    uint target_id;
    uint type;

    float max_speed;
    float max_attack_speed;
    float max_damage;
    
    uint status;
    uint motion_state;
    uint team_id;
    
    float radius;
    float health;
    float max_health;
    float action_time;

    uint entity_id; 
    uint generation;
    uint next_list_item;
    uint status_effects_list_head;
};

layout(std430, binding = AGENTS_ARRAY_BUFFER_BINDING)volatile coherent buffer AgentsArray{
    uint agent_freelist_head;
    uint agents_count;
    uint max_agents_count; 
    uint agents_padding;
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
    new_agent.generation = agents[new_id].generation;
    agents[new_id] = new_agent;
    atomicAdd(agents_count, 1);
    
    return new_id;
}

void eraseAgent(uint entity_id) 
{
    uint gen =  agents[entity_id].generation;
    agents[entity_id].generation = ((gen == 255) ? 0 : gen + 1);

    pushAgentFreelist(entity_id);
    atomicAdd(agents_count, -1u);
}

//! ########################################## //!
//! ########## HELPER FUNCITONS ############## //!
//! ########################################## //!

void setStatusBit(uint entity_id, uint bit_position)
{
    agents[entity_id].status |= (1u << bit_position);
}

Agent setStatusBit(Agent agent, uint bit_position)
{
    agent.status |= (1u << bit_position);
    return agent; 
}

Agent unsetStatusBit(Agent agent, uint bit_position)
{
    agent.status &= (~(1u << bit_position));
    return agent; 
}
void unsetStatusBit(uint entity_id, uint bit_position)
{
    agents[entity_id].status &= (~(1u << bit_position));
}

bool getStatusBit(uint entity_id, uint bit_position)
{
    return (agents[entity_id].status & (1u << bit_position)) != 0u;
}
bool getStatusBit(Agent agent, uint bit_position)
{
    return (agent.status & (1u << bit_position)) != 0u;
}

struct Target
{
    uint generation;
    uint entity_id;
};

Target getTarget(uint target_id)
{
    Target target;
    target.generation = bitfieldExtract(target_id, 24, 8);
    target.entity_id = bitfieldExtract(target_id, 0, 24);
    return target;
}

uint targetId(Target target)
{
    return (target.generation << 24) | target.entity_id;
}


#endif //ENEMY_H