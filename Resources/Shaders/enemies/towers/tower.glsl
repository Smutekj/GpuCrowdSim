#ifndef TOWER_H
#define TOWER_H


struct Tower{
    uint entity_id;
    uint target_id;
    
    float range;
    float attack_speed;
    float damage;

    uint projectile_type;

    uint sprite_id;
    uint entity_generation;
    uint cpu_id;
};


#endif //TOWER_H