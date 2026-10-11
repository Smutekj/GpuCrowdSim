#ifndef ENEMY_H
#define ENEMY_H

#include "commonCombat.h"
#include "entityId.glsl"

struct Agent{
    vec2 pos;
    vec2 vel;
    vec2 orient;

    uint target_id;
    uint type;

    float max_speed;
    float max_attack_speed;
    float max_damage;
    
    float speed;
    float inv_mass;
    
    uint status;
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

struct AgentPrototype
{
    float rotation_speed;
    float max_speed;
    float max_attack_speed;
    float max_damage;
    float max_health;
    float inv_mass;
    uint status;
};


//! ########################################## //!
//! ########## HELPER FUNCITONS ############## //!
//! ########################################## //!

uint setBit(uint bit_field, uint bit_position)
{
    return  bit_field | (1u << bit_position);
}
uint unsetBit(uint bit_field, uint bit_position)
{
    return  bit_field & (~(1u << bit_position));
}
bool getBit(uint bit_field, uint bit_position)
{
    return  (bit_field & (1u << bit_position)) != 0u;
}

//! the motion state lives in 2 bits of status at MOTION_STATE_BIT_OFFSET
uint getMotionState(uint status)
{
    return bitfieldExtract(status, MOTION_STATE_BIT_OFFSET, MOTION_STATE_BIT_COUNT);
}
uint setMotionState(uint status, uint new_motion_state)
{
    return bitfieldInsert(status, new_motion_state, MOTION_STATE_BIT_OFFSET, MOTION_STATE_BIT_COUNT);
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