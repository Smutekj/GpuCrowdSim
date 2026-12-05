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
    
    uint status;
};

#define ENTITY_IS_STATUS_EFFECT_PARTICLE_SPAWNER_STATUS     0
#define ENTITY_IS_AGENT_PARTICLE_SPAWNER_STATUS             1
#define DIES_WITH_ENTITY_PARTICLE_SPAWNER_STATUS            2
#define DIES_WITH_LIFETIME_PARTICLE_SPAWNER_STATUS          3

MAKE_GETSET2(ParticleSpawner, V1, v1_v2, 0, 16, 0.0, 1.0)
MAKE_GETSET2(ParticleSpawner, V2, v1_v2, 16, 16, 0.0, 1.0)

void setStatusBit(inout ParticleSpawner goal, uint bit_offset)
{
    goal.status |= (1u << bit_offset);
}
void setStatus(inout ParticleSpawner goal, uint bit_offset)
{
    setStatusBit(goal, bit_offset);
}
void unsetStatusBit(inout ParticleSpawner goal, uint bit_offset)
{
    goal.status &= (~(1u << bit_offset));
}
void unsetStatus(inout ParticleSpawner goal, uint bit_offset)
{
    unsetStatusBit(goal, bit_offset);
}
bool isStatusSet(inout ParticleSpawner goal, uint bit_offset)
{
    return (goal.status & (1u << bit_offset)) != 0u;
}

#endif //PARTICLE_SPAWNER_H