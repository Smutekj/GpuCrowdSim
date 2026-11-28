#ifndef PARTICLE_H
#define PARTICLE_H

#include "commonBindings.h"
#include "getSetMacros.glsl"

struct Particle {
    vec2 pos;
    vec2 vel;
    
    vec2 scale;
    
    uint color1;
    uint color2;
    float angle;
    uint v1_v2;
    
    float life_time;
    float age;
    
    uint owner_id;
    uint type;
};

MAKE_GETSET2(Particle, V1, v1_v2, 0, 16, 0.0, 1.0)
MAKE_GETSET2(Particle, V2, v1_v2, 16, 16, 0.0, 1.0)

struct ParticlesDefinition {
    vec4 target_color1;
    vec4 target_color2;
    vec2 force;
    vec2 final_size_factor;
    float slow_factor;
    float alpha_change_speed1;
    float alpha_change_speed2;
    
    float angle_vel;

    uint sprite_id;
    uint type;
};


layout(std140, binding = PARTICLE_DEFINITIONS_UNIFORM_BINDING)uniform ParticleDefinitionsGPU{
    ParticlesDefinition particle_definitions[PARTICLE_DEFINITIONS_MAX_COUNT];
};

#endif //PARTICLE_H