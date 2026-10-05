#ifndef PARTICLE_SPAWNER_H
#define PARTICLE_SPAWNER_H

#include "commonBindings.h"

//! determines when, where and how many particles spawn
//! definition tells us how particles move and how they are drawn
struct ParticleSpawner {
    vec4 color1;
    vec4 color2;

    vec2 pos; 
    vec2 scale; 
    vec2 vel; 

    float particle_lifetime;
    float particle_lifetime_spread;

    float angle;
    float angle_spread;
    
    float speed;
    float speed_spread;

    float timer;

    float spawn_rate; //! particles per second
    uint spawned_count;
    uint max_spawn_count;
    float lifetime;
    
    uint definition_index;
    uint entity_id;
};


#endif //PARTICLE_SPAWNER_H