#ifndef WEAPON_H
#define WEAPON_H


struct Weapon{
    uint agent_id;
    uint target_id;
    uint cpu_id;
    
    float range;
    float attack_speed;
    float damage;

    float action_time;

    uint type;
};

struct HealingWeapon
{
    uint agent_id;
    uint target_id;
    uint cpu_id;
    
    float range;
    float heal_amount;

    float action_time;
    
    uint type;
};


#endif //WEAPON_H