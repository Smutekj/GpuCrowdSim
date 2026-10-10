#ifndef SPAWNER_H
#define SPAWNER_H


struct Spawner
{
    uint agent_id;
    uint target_id;
    
    uint enemy_type;
    float spawn_rate;
    
    uint alive_count;
    uint max_alive_count;

    float timer;
    float lifetime;
    
    uint generation;
    uint type;
};


#endif //SPAWNER_H