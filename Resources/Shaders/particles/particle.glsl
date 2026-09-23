#ifndef PARTICLE_H
#define PARTICLE_H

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

struct ParticlesSpawner {
    vec4 color1;
    vec4 color2;

    vec2 pos; 
    vec2 scale; 
    vec2 vel; 

    float angle;
    
    float spawn_rate;
    uint spawned_count;
    uint max_spawn_count;

    uint id;
};

struct ParticlesGpu
{
    ParticlesDefinition def;
    ParticlesSpawner spawner;

    uint entity_id;
};

// layout(std430, binding = PARTICLE_OWNER_BUFFER_BINDING)buffer ParticleDefinitionsGPUIn {
//     int particle_owners_in_count;
//     ParticlesGpu particle_owners_in[];
// };


#endif //PARTICLE_H