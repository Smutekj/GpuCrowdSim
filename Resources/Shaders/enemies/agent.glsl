#ifndef ENEMY_H
#define ENEMY_H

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


//! ########################################## //!
//! ########## HELPER FUNCITONS ############## //!
//! ########################################## //!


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