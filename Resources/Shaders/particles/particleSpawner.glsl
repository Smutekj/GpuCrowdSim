#ifndef PARTICLE_SPAWNER_H
#define PARTICLE_SPAWNER_H

#include "commonBindings.h"
#include "getSetMacros.glsl"

//! determines when, where and how many particles spawn
//! definition tells us how particles move and how they are drawn
struct ParticleSpawner {
    vec4 color1;
    vec4 color2;

    vec2 pos; 
    vec2 scale; 
    float size_spread;
    uint v1_v2;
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

MAKE_GETSET2(ParticleSpawner, V1, v1_v2, 0, 16, 0.0, 1.0)
MAKE_GETSET2(ParticleSpawner, V2, v1_v2, 16, 16, 0.0, 1.0)

#endif //PARTICLE_SPAWNER_H