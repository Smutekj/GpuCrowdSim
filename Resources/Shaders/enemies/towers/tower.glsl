#ifndef TOWER_H
#define TOWER_H

#define TOWER_STATUS_TURNS_IDLE 0
#define TOWER_STATUS_TURNS_TO_ENEMY 1

struct Tower{
    uvec2 grid_size;
    uvec2 grid_pos;

    float turn_speed;
    float action_time;
    uint agent_id;
    uint cpu_id;
    
    uint status;
    uint type;
};

void setStatus(inout Tower tower, uint bit_position)
{
    tower.status |= (1u << bit_position); 
}
void unsetStatusin(out Tower tower, uint bit_position)
{
    tower.status &= (~(1u << bit_position)); 
}
bool isStatusSet(Tower tower, uint bit_position)
{
    return (tower.status & (1u << bit_position)) != 0u;
}

#endif //TOWER_H