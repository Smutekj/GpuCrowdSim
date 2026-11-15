#ifndef SPAWNER_H
#define SPAWNER_H

#include "getSetMacros.glsl"

struct Spawner
{
    uint agent_id;
    
    uint alive_count;
    uint max_alive_count;

    float timer;
    float lifetime;
    
    float spawn_rate;
    uint spawn_rate_factors;
    float last_agent_health; //! 
    
    uint flowfield_id;
    
    float damage;
    float armor;
    float health;
    float range;
    float attack_speed;
    float speed;
    float inv_mass;
    float radius;
    uint enemy_type;

    uint generation;
    uint type;
};


MAKE_STATUS_GETSET(Spawner, type)

#endif //SPAWNER_H