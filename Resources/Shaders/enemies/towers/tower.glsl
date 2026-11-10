#ifndef TOWER_H
#define TOWER_H

#include "commonCombat.h"

struct Tower{
    uvec2 grid_size;
    uvec2 grid_pos;

    float turn_speed;
    float action_time;
    uint agent_id;
    uint cpu_id;
    
    uint anim_state;
    float anim_blend_time;
    float anim_state_time;
    float anim_offset;
    float anim_scale;
    float anim_offset_at_change;
    float anim_scale_at_change;
    
    uint status;
    uint type;
};


void setStatus(inout Tower tower, uint bit_position)
{
    tower.status |= (1u << bit_position); 
}
void unsetStatus(inout Tower tower, uint bit_position)
{
    tower.status &= (~(1u << bit_position)); 
}
bool isStatusSet(Tower tower, uint bit_position)
{
    return (tower.status & (1u << bit_position)) != 0u;
}

struct BuildingGridCell
{
    uint agent_id;
    
};

#endif //TOWER_H