#ifndef PARTICLE_H
#define PARTICLE_H

#include "commonBindings.h"

struct Particle {
    vec2 pos;
    vec2 vel;
    vec2 acc;
    
    vec2 scale;
    
    vec4 color1;
    vec4 color2;
    
    float angle;
    float v1;
    float v2;
    
    float life_time;
    float age;
    
    uint owner_id;
};

struct ParticlesDefinition {
    vec4 target_color1;
    vec4 target_color2;
    vec2 force;
    vec2 size_change_speed;
    float slow_factor;
    float alpha_change_speed1;
    float alpha_change_speed2;
    
    float angle_vel;

    uint sprite_id;
};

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

layout(std140, binding = PARTICLE_DEFINITIONS_UNIFORM_BINDING)uniform ParticleDefinitionsGPU{
    ParticlesDefinition particle_definitions[50];
};

layout(std430, binding = PARTICLE_SPAWNERS_IN_BUFFER_BINDING)buffer ParticleSpawnersIn{
    uint particle_spawners_in_count;
    uint particle_spawners_in[];
};
layout(std430, binding = PARTICLE_SPAWNERS_OUT_BUFFER_BINDING)buffer ParticleSpawnersOut{
    uint particle_spawners_out_count;
    uint particle_spawners_out[];
};

#include "objectPool.h"
#define NULL_PARTICLE_SPAWNER_ID 0
MAKE_OBJECT_POOL(ParticleSpawner,
                particle_spawner,
                definition_index,
                PARTICLE_SPAWNER_ARRAY_BUFFER_BINDING,
                NULL_PARTICLE_SPAWNER_ID)

// layout(std430, binding = PARTICLE_SPAWNER_ARRAY_BUFFER_BINDING)buffer ParticleSpawnersArray{
//     uint particle_spawners_freelist_head;
//     uint particle_spawners_count;
//     uint max_particle_spawners_count; 
//     ParticleSpawner particle_spawners[];
// };

// #define NULL_PARTICLE_SPAWNER_ID 0
// uint popParticleSpawnerFreelist() 
// {
//     uint old_head = atomicAdd(particle_spawners_freelist_head, 0); // atomic read
//     while (old_head != 0)
//     {
//         uint next_head = particle_spawners[old_head].definition_index;
//         uint prev = atomicCompSwap(particle_spawners_freelist_head, old_head, next_head);
//         if (prev == old_head)
//         {
//             return old_head; // success, we own this slot
//         }
//         old_head = prev; // someone else won, retry with the new head
//     }
//     return NULL_PARTICLE_SPAWNER_ID;
// }

// void pushParticleSpawnerFreelist(uint id)
// {
//     while (true)
//     {
//         uint old_head = atomicAdd(particle_spawners_freelist_head, 0);
//         particle_spawners[id].definition_index = old_head;
//         uint prev = atomicCompSwap(particle_spawners_freelist_head, old_head, id);
//         if (prev == old_head)
//         {
//             return;
//         }
//         old_head = prev;
//     }
// }

// uint insertParticleSpawner(ParticleSpawner new_particle_spawner)
// {
//     //! we take id from freelist and push the entity_id to the end of the particle_spawner-id-vector 
//     uint new_id = popParticleSpawnerFreelist();
    
//     if(new_id == NULL_PARTICLE_SPAWNER_ID)
//     {
//         new_id = atomicAdd(max_particle_spawners_count, 1) + 1;
//     }  

//     particle_spawners[new_id] = new_particle_spawner;
//     atomicAdd(particle_spawners_count, 1);
    
//     uint new_count = atomicAdd(particle_spawners_out_count, 1);
//     particle_spawners_out[new_count] = new_id;
    
//     return new_id;
// }


#endif //PARTICLE_H