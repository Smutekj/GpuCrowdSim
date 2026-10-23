#ifndef PARTICLE_H
#define PARTICLE_H

#include "commonBindings.h"

struct Particle {
    vec2 pos;
    vec2 vel;
    
    vec2 scale;
    
    uint color1;
    uint color2;
     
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


layout(std140, binding = PARTICLE_DEFINITIONS_UNIFORM_BINDING)uniform ParticleDefinitionsGPU{
    ParticlesDefinition particle_definitions[PARTICLE_DEFINITIONS_MAX_COUNT];
};

#endif //PARTICLE_H