#ifndef TOWER_GUN_H
#define TOWER_GUN_H

#line 5 __FILE__ 

#ifdef UPDATE 
void spawnParticlesOnShootingGun(Agent agent)
{
    vec2 radius_angle = getRadiusAngle(agent);
    float agent_radius = radius_angle.x;
    float angle = radius_angle.y;
    vec2 agent_orient = vec2(cos(angle), sin(angle));

    ParticleSpawner spawner;
    spawner.pos = agent.pos + agent_orient * agent_radius;
    spawner.lifetime = 0.02;
    spawner.particle_lifetime = 0.5;
    spawner.particle_lifetime_spread = 0.0;
    spawner.color1 = vec4(0,1.2,0.5,1);
    spawner.color2 = vec4(0,0,1,1);
    spawner.scale = vec2(agent_radius/6.f);
    spawner.spawn_rate = 200;
    spawner.angle_spread = 1.42f;
    spawner.angle = atan(agent_orient.y, agent_orient.x);
    spawner.vel = vec2(0.f);
    spawner.speed = 0.015; 
    spawner.speed_spread = 0.0085;
    spawner.definition_index = 0;
    spawner.timer = 0.;
    spawner.entity_id = NULL_ENTITY_ID;

    uint new_count = atomicAdd(new_particle_spawners_count, 1u);
    new_particle_spawners[new_count] = spawner;
}

void updateGunTower(inout Tower tower, inout Agent agent, uint target_agent_index, float dt)
{
    if(target_agent_index != NULL_AGENT_ID)
    {
        //! shoot projectile
        agent.action_time += dt;
        float attack_cooldown = 1. / agent.max_attack_speed;
        if(agent.action_time > attack_cooldown)
        {
            agent.action_time = 0.f;

            vec2 target_dr = normalize(agents[target_agent_index].pos - agent.pos);
            
            float projectile_speed = 0.6;
            Projectile new_projectile;
            new_projectile.pos            = agent.pos;
            new_projectile.vel            = target_dr * projectile_speed;
            new_projectile.target_id      = target_agent_index;
            new_projectile.status         = 0;
            new_projectile.team_id        = getTeamId(agent);
            new_projectile.damage         = agent.max_damage;
            new_projectile.radius         = getRadius(agent)*0.08f;
            new_projectile.hit_points     = 1;
            new_projectile.type           = 0;
            new_projectile.lifetime       = agent.max_range / projectile_speed;
            
            uint new_proj_id = atomicAdd(new_projectiles_count, 1);
            new_projectiles[new_proj_id] = new_projectile;
            
            spawnParticlesOnShootingGun(agent);
        }
    }
}
#endif //UPDATE

#ifdef DRAW
void drawGunTower(in Tower tower, in Agent agent)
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

    //! shadow
    GunTowerVertexAttributes tower_va;
    tower_va.world_pos = agent.pos + vec2(0., -agent_radius * 0.6f);
    tower_va.scale = vec2(0., 1.);
    tower_va.radius = 1.3*agent_radius;
    tower_va.angle = agent_angle;
    tower_va.outline_color = vec4(0.5, 0.5, 0.5, 0.5);
    tower_va.color = vec4(vec3(0.f), 1.f);
    tower_va.outline_width = agent_radius * 0.30f;
    tower_va.status = 0u; //agent_motion_state == AGENT_STATE_FIGHTING ? 1u : 0u;
    tower_va.time = agent.action_time;
    uint new_slot = atomicAdd(gun_towers_alive_in_count, 1u);
    gun_towers_alive_in[new_slot] = tower_va;

    //! draw 
    vec4 gun_colors = vec4(5.1, 5.1, 8.1, 0.8);
    tower_va.world_pos = agent.pos;
    tower_va.scale = vec2(1.3*x_scale/CONFIG_TILE_DIM, 1.);
    tower_va.radius = 1.3*agent_radius;
    tower_va.angle = agent_angle;
    tower_va.outline_color = gun_colors;
    tower_va.color = vec4(vec3(0.f), 0.f);
    tower_va.outline_width = agent_radius * 0.30f;
    tower_va.status = 0u; //agent_motion_state == AGENT_STATE_FIGHTING ? 1u : 0u;
    tower_va.time = agent.action_time;
    
    new_slot = atomicAdd(gun_towers_alive_in_count, 1u);
    gun_towers_alive_in[new_slot] = tower_va;
}
#endif //DRAW


#endif // TOWER_GUN_H