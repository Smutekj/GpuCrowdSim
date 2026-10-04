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