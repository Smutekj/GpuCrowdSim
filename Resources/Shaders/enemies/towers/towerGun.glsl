#ifndef TOWER_GUN_H
#define TOWER_GUN_H


#ifdef UPDATE 

#include "lygia/animation/easing.glsl"
#include "animUtils.glsl"

#line 11 10 

float cannonRecoil(float t,  float time_scale, float amplitude)
{
    const float KICK_TIME = 0.25;
    const float DAMPING   = 2.0;
    const float SPRING    = 8.0;

    // Convert real time to animation time
    t /= max(time_scale, 0.0001);

    // Phase 1: fast ease-out kick (0 -> 1)
    float k = clamp(t / KICK_TIME, 0.0, 1.0);
    float kick = 1.0 - pow(1.0 - k, 3.0);

    // Phase 2: damped spring return (1 -> 0, small overshoot)
    float r = max(t - KICK_TIME, 0.0);
    float ret = exp(-DAMPING * r) * cos(SPRING * r);

    return amplitude * (t < KICK_TIME ? kick : ret);
}


float scaleBump(float action_time, float anim_period)
{
    float agent_radius = 1.;
    float t0 = anim_period * 0.0;
    float t1 = anim_period * 0.2;
    float t2 = anim_period * 0.7;
    float t3 = anim_period * 1.0;
    float time0 = clamp(action_time - t0, 0., t1 - t0) / (t1 - t0);
    float time1 = clamp(action_time - t1, 0., t2 - t1) / (t2 - t1);
    float time2 = clamp(action_time - t2, 0., t3 - t2) / (t3 - t2);
    float max_radius = agent_radius * 1.15;
    float min_radius = agent_radius * 0.9;
    float animated_radius1 = mix(agent_radius, max_radius, exponentialIn(time0));
    float animated_radius2 = mix(max_radius, min_radius, linearIn(time1));
    float animated_radius3 = mix(min_radius, agent_radius, linearIn(time2));
    float animated_radius = rect(action_time, t0, t1)  * animated_radius1 +
                            rect(action_time, t1, t2)  * animated_radius2 +
                            step(t2, action_time)  * animated_radius3 ;
    return animated_radius;
}


TowerPose getGunTargetPose(uint state, float state_time, float action_time, float anim_period)
{
    TowerPose p;
    
    if(state == ANIM_STATE_FIGHTING)
    {
        p.offset = cannonRecoil(action_time, anim_period, -0.3f);
        p.scale  = mix(0.9, 1.0, p.offset);
    }
    else if(state == ANIM_STATE_BUILDING)
    {
        float t = clamp(state_time / BUILDING_BUILD_TIME, 0., 1.);
        p.offset = 0.;
        p.scale  = 0.9 * buildingAnim(t, 1.);   
    }
    else // IDLE
    {
        p.offset = 0.;
        p.scale  = 0.9;
    }
    return p;
}
void updateGunTowerAnim(inout Tower tower, uint requested_anim_state, float anim_period, float dt)
{
    tower.anim_state_time += dt;
    tower.anim_blend_time += dt;

    if(requested_anim_state != tower.anim_state)
    {
        // Snapshot what's on screen right now, so interrupted blends stay smooth.
        tower.anim_offset_at_change = tower.anim_offset;
        tower.anim_scale_at_change  = tower.anim_scale;
        tower.anim_state       = requested_anim_state;
        tower.anim_state_time  = 0.;
        tower.anim_blend_time  = 0.;
    }

    TowerPose target = getGunTargetPose(tower.anim_state, tower.anim_state_time,
                                     tower.action_time, anim_period);

    float t = clamp(tower.anim_blend_time / ANIM_BLEND_DURATION, 0., 1.);
    t = t*t*(3. - 2.*t); // smoothstep

    tower.anim_offset = mix(tower.anim_offset_at_change, target.offset, t);
    tower.anim_scale  = mix(tower.anim_scale_at_change, target.scale,  t);
}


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
    bool is_building = isStatusSet(tower, TOWER_STATUS_BUILDING);
    bool is_fighting = !is_building && getMotionState(agent.status) == AGENT_STATE_FIGHTING;

    float attack_speed = getAttackSpeed(agent);
    if(is_fighting)
    {
        if(agent.action_time < dt/2.)
        {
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
            
            Event e;
            e.pos = agent.pos;
            e.type = GUN_PROJECTILE_SHOT_EVENT_TYPE;
            pushEvent(e);
        }
        
        agent.action_time += dt;
        tower.action_time += dt;
        if(agent.action_time >= 1. /attack_speed)
        {
            agent.status = setMotionState(agent.status, AGENT_STATE_TURNING);
            agent.action_time = 0.;
            tower.action_time = 0.;
        }
    }
}
#endif //UPDATE

#ifdef DRAW
#include "lygia/animation/easing.glsl"

#line 79 __FILE__

void drawGunTower(in Tower tower, in Agent agent)
{
    vec2 radius_angle = getRadiusAngle(agent);
    float agent_radius = radius_angle.x;
    float agent_angle = radius_angle.y;
    vec2 agent_orient = vec2(cos(agent_angle), sin(agent_angle));

    float recoil = agent_radius * tower.anim_offset;
    float animated_radius = agent_radius * tower.anim_scale;
    vec4 gun_colors = vec4(1.1, 1.1, 1.3, 1.0);
    //! shadow
    ShapeVertexAttributes tower_va;
    tower_va.pos = agent.pos + vec2(0., -agent_radius*0.23f);
    tower_va.pos += recoil * agent_orient;
    tower_va.scale = vec2(animated_radius);
    tower_va.scale2 = vec2(animated_radius*0.7f, animated_radius*0.9);
    tower_va.corner_radius = tower_va.scale.x/2.f;;
    tower_va.angle = agent_angle;
    tower_va.outline_color = vec4(gun_colors.rgb*0.3, 1.);
    tower_va.color = vec4(gun_colors.rgb*0.03, 1.);
    tower_va.outline_width = animated_radius * 0.35f;
    tower_va.smooth_factor = animated_radius * 0.15f;
    tower_va.depth = 1u;
    tower_va.shape_type = RECT_SHAPE_TYPE;
    uint new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;

    //! tower itself
    tower_va.pos = agent.pos;
    tower_va.pos += recoil * agent_orient;
    tower_va.outline_color = gun_colors;
    tower_va.color = vec4(gun_colors.rgb*0.03, 1.0);
    tower_va.depth = uint(round((agent.pos.y + agent.pos.x)/(CONFIG_TILE_DIM*256.) * 100000.f));
    new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;
    //! gun 
    ShapeVertexAttributes gun_va = tower_va;
    gun_va.depth -= 1u;
    gun_va.pos = agent.pos + agent_orient * tower_va.scale.x*0.4f + agent_orient * recoil;
    gun_va.scale = vec2(agent_radius);
    gun_va.scale2 = vec2(agent_radius*0.8f, agent_radius * 0.2f);
    gun_va.outline_width = agent_radius*0.2f;
    gun_va.corner_radius = agent_radius*0.1f;
    new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = gun_va;
}
#endif //DRAW


#endif // TOWER_GUN_H