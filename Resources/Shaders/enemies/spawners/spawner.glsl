#ifndef SPAWNER_H
#define SPAWNER_H


struct Spawner
{
    uint agent_id;
    
    uint alive_count;
    uint max_alive_count;

    float timer;
    float lifetime;
    
    float spawn_rate;
    float day_spawn_rate_factor;
    float night_spawn_rate_factor;
    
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


#endif //SPAWNER_H