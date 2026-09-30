#ifndef TOWER_H
#define TOWER_H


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


#endif //TOWER_H