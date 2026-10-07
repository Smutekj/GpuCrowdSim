#ifndef WEAPON_H
#define WEAPON_H


struct Weapon{
    uint agent_id;
    uint target_id;
    
    float range;
    float attack_speed;
    float damage;

    float action_time;

    uint projectile_type;
};


#endif //WEAPON_H