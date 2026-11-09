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
    agent.action_time += dt;
    if(target_agent_index != NULL_AGENT_ID)
    {
        //! shoot projectile
        // agent.action_time += dt;
        float attack_speed = getAttackSpeed(agent);
        float attack_cooldown = 1. / attack_speed;
        if(agent.action_time > attack_cooldown)
        {
            agent.action_time = 0.f;

            vec2 target_dr = normalize(agents[target_agent_index].pos - agent.pos);
            
            float projectile_speed = 0.6;
            Projectile new_projectile;
            new_projectile.pos            = agent.pos;
            new_projectile.vel            = target_dr * projectile_speed;
            new_projectile.target_id      = encodeId(target_agent_index, getGeneration(agents[target_agent_index]));
            new_projectile.status         = 0;
            new_projectile.team_id        = getTeamId(agent);
            new_projectile.damage         = getDamage(agent);
            new_projectile.radius         = getRadius(agent)*0.08f;
            new_projectile.hit_points     = 10;
            setSplitCount(new_projectile, 3u);
            new_projectile.type           = BASIC_PROJECTILE_TYPE;
            new_projectile.lifetime       = getRange(agent) / projectile_speed;
            
            // new_projectile.status = setBit(new_projectile.status, TARGETED_PROJECTILE_STATUS_BIT);
            new_projectile.status = setBit(new_projectile.status, PASSES_WALLS_PROJECTILE_STATUS_BIT);
            
            uint new_proj_id = atomicAdd(new_projectiles_count, 1u);
            new_projectiles[new_proj_id] = new_projectile;
            
            spawnParticlesOnShootingGun(agent);
        }
    }
}
#endif //UPDATE

#ifdef DRAW
#include "lygia/animation/easing.glsl"

#line 79 __FILE__

float recoil(float t, float period, float amplitude)
{
    float t0 = period * 0.0;
    float t1 = period * 0.2;
    float t2 = period * 1.0;
    float time0 = clamp(t - t0, 0., t1 - t0) / (t1 - t0);
    float time1 = clamp(t - t1, 0., t2 - t1) / (t2 - t1);
    float y1 = mix(0., amplitude, linearIn(time0));
    float y2 = mix(y1, 0., linearIn(time1));
    float y = rect(t, t0, t1) * y1 +
              rect(t, t1, t2) * y2;
    return y;
}

float cannonRecoil(float t,  float timeScale, float amplitude)
{
    const float KICK_TIME = 0.25;
    const float DAMPING   = 2.0;
    const float SPRING    = 8.0;

    // Convert real time to animation time
    t /= max(timeScale, 0.0001);

    // Phase 1: fast ease-out kick (0 -> 1)
    float k = clamp(t / KICK_TIME, 0.0, 1.0);
    float kick = 1.0 - pow(1.0 - k, 3.0);

    // Phase 2: damped spring return (1 -> 0, small overshoot)
    float r = max(t - KICK_TIME, 0.0);
    float ret = exp(-DAMPING * r) * cos(SPRING * r);

    return amplitude * (t < KICK_TIME ? kick : ret);
}

void drawGunTower(in Tower tower, in Agent agent)
{
    vec2 radius_angle = getRadiusAngle(agent);
    float agent_radius = radius_angle.x;
    float agent_angle = radius_angle.y;
    vec2 agent_orient = vec2(cos(agent_angle), sin(agent_angle));

    float attack_speed = getAttackSpeed(agent);
    float anim_period = 1.0/attack_speed;
    float t0 = anim_period * 0.0;
    float t1 = anim_period * 0.2;
    float t2 = anim_period * 0.7;
    float t3 = anim_period * 1.0;
    float time0 = clamp(agent.action_time - t0, 0., t1 - t0) / (t1 - t0);
    float time1 = clamp(agent.action_time - t1, 0., t2 - t1) / (t2 - t1);
    float time2 = clamp(agent.action_time - t2, 0., t3 - t2) / (t3 - t2);
    float max_radius = agent_radius * 1.15;
    float min_radius = agent_radius * 0.9;
    float animated_radius1 = mix(agent_radius, max_radius, exponentialIn(time0));
    float animated_radius2 = mix(max_radius, min_radius, linearIn(time1));
    float animated_radius3 = mix(min_radius, agent_radius, linearIn(time2));
    float animated_radius = rect(agent.action_time, t0, t1)  * animated_radius1 +
                            rect(agent.action_time, t1, t2)  * animated_radius2 +
                            step(t2, agent.action_time)  * animated_radius3 ;

    t0 = anim_period * 0.0;
    t1 = anim_period * 0.4;
    t2 = anim_period * 1.0;
    time0 = clamp(agent.action_time - t0, 0., t1 - t0) / (t1 - t0);
    time1 = clamp(agent.action_time - t1, 0., t2 - t1) / (t2 - t1);
    float max_offset  = -agent_radius * 0.25;
    float animated_offset1  = mix(0.f, max_offset, exponentialIn(time0));
    float animated_offset2 = mix(max_offset, 0.f, linearIn(time1));
    float animated_offset = rect(agent.action_time, t0, t1)  * animated_offset1 +
                            step(t1, agent.action_time)  * animated_offset2 ;
    

    float rec = cannonRecoil(agent.action_time, anim_period, -agent_radius*0.3f);
    vec4 gun_colors = vec4(1.1, 1.1, 1.3, 1.0);
    //! shadow
    ShapeVertexAttributes tower_va;
    tower_va.pos = agent.pos + vec2(0., -agent_radius*0.23f);
    tower_va.pos += rec * agent_orient;
    tower_va.scale = vec2(animated_radius*0.8f, animated_radius);
    tower_va.corner_radius = tower_va.scale.x/2.f;;
    tower_va.angle = agent_angle;
    tower_va.outline_color = vec4(gun_colors.rgb*0.3, 1.);
    tower_va.color = vec4(gun_colors.rgb*0.3, 1.);
    tower_va.outline_width = animated_radius * 0.35f;
    tower_va.smooth_factor = animated_radius * 0.15f;
    tower_va.depth = 1u;
    tower_va.shape_type = RECT_SHAPE_TYPE;
    uint new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;

    //! tower itself
    tower_va.pos = agent.pos;
    tower_va.pos += rec * agent_orient;
    tower_va.outline_color = gun_colors;
    tower_va.color = vec4(gun_colors.rgb*0.3, 1.0);
    tower_va.depth = uint(round((agent.pos.y + agent.pos.x)/(CONFIG_TILE_DIM*256.) * 100000.f));
    new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;
    //! gun 
    ShapeVertexAttributes gun_va = tower_va;
    gun_va.depth -= 1u;
    gun_va.pos = agent.pos + agent_orient * tower_va.scale.x*0.7f + agent_orient * animated_offset;
    gun_va.scale = vec2(agent_radius*0.8f, agent_radius * 0.2f);
    gun_va.outline_width = agent_radius*0.2f;
    gun_va.corner_radius = agent_radius*0.1f;
    new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = gun_va;
    
    // //! shadow
    // GunTowerVertexAttributes tower_va;
    // tower_va.world_pos = agent.pos + vec2(0., -agent_radius * 0.6f);
    // tower_va.scale = vec2(0., 1.);
    // tower_va.radius = 1.3*agent_radius;
    // tower_va.angle = agent_angle;
    // tower_va.outline_color = vec4(0.5, 0.5, 0.5, 0.5);
    // tower_va.color = vec4(vec3(0.f), 1.f);
    // tower_va.outline_width = agent_radius * 0.30f;
    // tower_va.status = 0u; //agent_motion_state == AGENT_STATE_FIGHTING ? 1u : 0u;
    // tower_va.time = agent.action_time;
    // uint new_slot = atomicAdd(gun_towers_alive_in_count, 1u);
    // gun_towers_alive_in[new_slot] = tower_va;

    // //! draw 
    // tower_va.world_pos = agent.pos;
    // tower_va.scale = vec2(1.3*x_scale/CONFIG_TILE_DIM, 1.);
    // tower_va.radius = 1.3*agent_radius;
    // tower_va.angle = agent_angle;
    // tower_va.outline_color = gun_colors;
    // tower_va.color = vec4(vec3(0.f), 0.f);
    // tower_va.outline_width = agent_radius * 0.30f;
    // tower_va.status = 0u; //agent_motion_state == AGENT_STATE_FIGHTING ? 1u : 0u;
    // tower_va.time = agent.action_time;
    
    // new_slot = atomicAdd(gun_towers_alive_in_count, 1u);
    // gun_towers_alive_in[new_slot] = tower_va;
}
#endif //DRAW


#endif // TOWER_GUN_H