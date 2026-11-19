#ifndef UNIT_H
#define UNIT_H

#include "commonCombat.h"


struct Unit{
    vec2 focus_center;
    vec2 focus_dir;
    float focus_radius;
    float focus_angle_spread;

    vec2 pos;
    vec2 vel;
    vec2 orient;
    float radius;
    
    float damage;
    float attack_speed;
    float movement_speed;
    float max_health;

    uint target_mode;
    uint status;
};

struct UnitGpu
{
    uint agent_id;
    uint cpu_id;

    uint anim_state;
    float anim_blend_time;
    float anim_state_time;
    float anim_offset;

    float anim_scale;
    float anim_offset_at_change;
    float anim_scale_at_change;

    float attack_anim_time;
    float angle;
    float turn_speed;
    
    uint status;
    uint padding1;
    uint padding2;
    uint padding3;
};

void setStatus(inout UnitGpu unit, uint bit_position)
{
    unit.status |= (1u << bit_position); 
}
void unsetStatus(inout UnitGpu unit, uint bit_position)
{
    unit.status &= (~(1u << bit_position)); 
}
bool isStatusSet(UnitGpu unit, uint bit_position)
{
    return (unit.status & (1u << bit_position)) != 0u;
}


#define MAKE_UNIT_TO_AGENTS_BUFFER(binding_slot, specifiers) \
layout (std430, binding = binding_slot) specifiers buffer UnitToAgentIds \
{ \
    uint unit_to_agents_count; \
    uint unit_to_agents[]; \
};

#endif //UNIT_H