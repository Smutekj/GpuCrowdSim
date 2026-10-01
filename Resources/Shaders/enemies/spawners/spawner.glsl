#ifndef SPAWNER_H
#define SPAWNER_H


struct Spawner
{
    uint agent_id;
    uint target_id;
    
    uint enemy_type;
    float spawn_rate;

    float timer;
    float lifetime;
    
    uint type;
};


#endif //SPAWNER_H