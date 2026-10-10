#ifndef TOWER_H
#define TOWER_H


#define TOWER_TYPE_WALL 0
#define TOWER_TYPE_GUN 1
#define TOWER_TYPE_FLAME 2
#define TOWER_TYPE_HEALER 3

#define TOWER_STATUS_TURNS_IDLE 0
#define TOWER_STATUS_TURNS_TO_ENEMY 1
#define TOWER_STATUS_TURNS_TO_ENEMY 1

struct Tower{
    uint entity_id;
    uint target_id;
    
    float range;
    float attack_speed;
    float damage;

    uint status;
    uint type;

    uint sprite_id;
    uint entity_generation;
    uint cpu_id;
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