#ifndef PARTICLE_SPAWNER_HELPER_H
#define PARTICLE_SPAWNER_HELPER_H

#include "randUtils.glsl"
#include "particles/particleSpawner.glsl"
#include "particles/particle.glsl"
#line 6 35

Particle spawnParticle(ParticleSpawner spawner, vec2 orient, uint index)
{
    Particle p;

    // Random numbers.
    float r1 = rand(vec2(u_time, spawner.timer * 5.0 * float(index)));
    float r2 = rand(vec2(u_time * 7.31, spawner.timer * 13.17 * float(index)));

    // Random angle.
    float angle = spawner.angle +
                  (r1 * 2.0 - 1.0) * spawner.angle_spread;

    //! rotate from orient by angle
    mat2 rotation = {vec2(orient.x, orient.y), vec2(-orient.y, orient.x)};
    vec2 dir = rotation * vec2(cos(angle), sin(angle));

    // Random speed.
    float speed = spawner.speed + (r2 * 2.0 - 1.0) * spawner.speed_spread;

    // Random lifetime.
    float lifetime = spawner.particle_lifetime +
                     (rand(vec2(spawner.timer * 19.3,
                                spawner.timer * 3.71)) * 2.0 - 1.0)
                     * spawner.particle_lifetime_spread;
    float random_size = 2.*rand(vec2(spawner.timer * 29.17, spawner.timer * 17.31 + float(index))) - 1.0;
    float size_factor = max(0.0, 1.0 + random_size * spawner.size_spread);

    p.pos = spawner.pos;
    p.angle = 0.;
    setV1(p, getV1(spawner));
    setV2(p, getV2(spawner));
    p.vel = spawner.vel + dir * max(0.0, speed);
    p.scale = spawner.scale * size_factor;
    p.age = 0.;
    p.life_time = max(0.0, lifetime);

    p.color1 = packUnorm4x8(spawner.color1);
    p.color2 = packUnorm4x8(spawner.color2);

    p.owner_id = spawner.definition_index;
    p.type = particle_definitions[spawner.definition_index].type;

    return p;
}

void spawnParticles(in ParticleSpawner spawner, vec2 orient, in uint seed )
{
    uint last_count = uint(floor((spawner.timer) * spawner.spawn_rate));
    uint curr_count = uint(floor((spawner.timer + u_dt) * spawner.spawn_rate));
    for(uint i = last_count; i < curr_count; ++i)
    {
        uint new_id =  atomicAdd(particles_alive_out_count, 1u);
        if(new_id >= PARTICLES_MAX_COUNT)
        {
            atomicAdd(particles_alive_out_count, -1u);
            break;
        }
        particles_alive_out[new_id] = spawnParticle(spawner, orient, i + seed);
    }
    
}

#endif //PARTICLE_SPAWNER_HELPER_H