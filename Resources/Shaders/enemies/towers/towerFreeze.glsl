#ifndef TOWER_FREEZE_H
#define TOWER_FREEZE_H

#line 5 __FILE__ 

#ifdef UPDATE 
void spawnParticlesOnFreezing(Agent agent)
{
    vec2 radius_angle = getRadiusAngle(agent);
    float agent_radius = radius_angle.x;
    float angle = radius_angle.y;
    vec2 agent_orient = vec2(cos(angle), sin(angle));

    ParticleSpawner spawner;
    spawner.pos = agent.pos;
    spawner.lifetime = 0.52;
    spawner.particle_lifetime = 0.5;
    spawner.particle_lifetime_spread = 0.0;
    spawner.color1 = vec4(0,1.8,3.5,1);
    spawner.color2 = vec4(0,0,1,1);
    spawner.scale = vec2(agent_radius/2.5f);
    spawner.spawn_rate = 300;
    spawner.angle_spread = 3.14f;
    spawner.angle = atan(agent_orient.y, agent_orient.x);
    spawner.vel = vec2(0.f);
    spawner.speed = 0.115; 
    spawner.speed_spread = 0.0285;
    spawner.definition_index = 1;
    spawner.timer = 0.;
    spawner.entity_id = NULL_ENTITY_ID;

    uint new_count = atomicAdd(new_particle_spawners_count, 1u);
    new_particle_spawners[new_count] = spawner;
}

void updateFreezeTower(inout Tower tower, inout Agent agent, uint agent_id, uint target_agent_index, float dt)
{
    if(target_agent_index != NULL_AGENT_ID)
    {
        //! shoot projectile
        agent.action_time += dt;
        float attack_cooldown = 1. / agent.max_attack_speed;
        if(agent.action_time > attack_cooldown)
        {
            agent.action_time = 0.f;
            
            AreaEffect freeze;
            freeze.pos = agent.pos;
            freeze.scale = vec2(5.*CONFIG_TILE_DIM, 5.*CONFIG_TILE_DIM);
            freeze.radius_angle = vec2(5.*CONFIG_TILE_DIM, 0.);
            freeze.time = 0.;
            freeze.lifetime = 0.06;
            freeze.damage = 0.;
            freeze.instant_damage = 0.;
            freeze.status = 0;
            freeze.type = FREEZE_AREA_EFFECT_TYPE;
            freeze.team_id = getTeamId(agent);
            freeze.status_effect_duration = 2.f;
            freeze.status_effect_value1 = 0.f;
            freeze.status_effect_value2 = 0.f;
            freeze.applier_agent_id = agent_id;
            
            uint new_area_slot = atomicAdd(new_area_effects_count, 1u);
            new_area_effects[new_area_slot] = freeze;
            
            spawnParticlesOnFreezing(agent);
        }
    }
}
#endif //UPDATE

#ifdef DRAW
void drawFreezeTower(in Tower tower, in Agent agent)
{
    vec2 radius_angle = getRadiusAngle(agent);
    float agent_radius = radius_angle.x;
    float agent_angle = radius_angle.y;
    vec2 agent_orient = vec2(cos(agent_angle), sin(agent_angle));

    float anim_period = 0.5;
    float expansion_time = anim_period * 0.7;
    float contraction_time = anim_period * 0.3;
    float agent_action_time = mod(agent.action_time, anim_period);
    float expand   = clamp(agent_action_time / expansion_time, 0., 1.);
    float contract = clamp((agent_action_time - expansion_time) / contraction_time, 0., 1.);
    float max_x_scale = agent_radius * 0.5;
    float min_x_scale = agent_radius * 0.3;
    float x_scale = mix(max_x_scale, min_x_scale, expand * (1. - contract));

    //! draw towers
    vec4 gun_colors = vec4(0.1, 1.5, 3.1, 1.3);
    GunTowerVertexAttributes tower_va;
    tower_va.world_pos = agent.pos;
    tower_va.scale = vec2(0., 1.);
    tower_va.radius = 1.2*agent_radius;
    tower_va.angle = agent_angle;
    tower_va.outline_color = gun_colors;
    tower_va.color = vec4(vec3(0., 0.5, 1.), 0.3f);
    tower_va.outline_width = agent_radius * 0.38f;
    tower_va.status = 0u; //agent_motion_state == AGENT_STATE_FIGHTING ? 1u : 0u;
    tower_va.time = agent.action_time;
    
    uint new_slot = atomicAdd(gun_towers_alive_in_count, 1u);
    gun_towers_alive_in[new_slot] = tower_va;
}
#endif //DRAW


#endif // TOWER_FREEZE_H