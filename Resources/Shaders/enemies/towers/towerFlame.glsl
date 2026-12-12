#ifndef TOWER_FLAME_H
#define TOWER_FLAME_H

#include "randUtils.glsl"

#line 5 __FILE__ 

#ifdef UPDATE_ANIM

TowerPose getFlameTargetPose(uint state, float state_time, float action_time, float anim_period)
{
    TowerPose p;
    if(state == ANIM_STATE_FIGHTING)
    {
        float t = fract(4.*(action_time / anim_period));
        float anim = peak(action_time, 0., 0.5, 1., 1.);

        p.offset = 1.;
        p.scale  = mix(0.7, 1., anim);
    }
    else if(state == ANIM_STATE_BUILDING)
    {
        float t = clamp(state_time / BUILDING_BUILD_TIME, 0., 1.);
        p.offset = peak(t, 0., 0.25, 1., 1.);
        p.scale  = 0.9 * buildingAnim(t, 1.);   
    }
    else // IDLE
    {
        p.offset = 0.;
        p.scale  = 0.9;
    }
    return p;
}
void updateFlameTowerAnim(inout Tower tower, uint requested_anim_state, float anim_period, float dt)
{
    float blend_durations[3];
    blend_durations[ANIM_STATE_FIGHTING] = 1.;
    blend_durations[ANIM_STATE_BUILDING] = ANIM_BLEND_DURATION;
    blend_durations[ANIM_STATE_IDLE] = 1.;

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

    TowerPose target = getFlameTargetPose(tower.anim_state, tower.anim_state_time, tower.action_time, anim_period);

    float t = clamp(tower.anim_blend_time / blend_durations[requested_anim_state], 0., 1.);
    t = t*t*(3. - 2.*t); // smoothstep

    tower.anim_offset = mix(tower.anim_offset_at_change, target.offset, t);
    tower.anim_scale  = mix(tower.anim_scale_at_change,  target.scale,  t);
}
#endif //UPDATE_ANIM

#ifdef UPDATE
void spawnParticlesOnShootingFlame(Agent agent)
{
    vec2 radius_angle = getRadiusAngle(agent);
    float agent_radius = radius_angle.x;
    float angle = radius_angle.y;
    vec2 agent_orient = vec2(cos(angle), sin(angle));

    ParticleSpawner spawner;
    setV1(spawner, 0.25);
    setV2(spawner, 0.0);
    spawner.pos = agent.pos + agent_orient * agent_radius * 0.8;
    spawner.lifetime = 0.02;
    spawner.particle_lifetime = 0.5;
    spawner.particle_lifetime_spread = 0.0;
    spawner.color1 = vec4(1,0.3,0.,0.8);
    spawner.color2 = vec4(0,0,1,1);
    spawner.scale = vec2(agent_radius/6.f);
    spawner.size_spread = 0.0;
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

void updateFlameTower(inout Tower tower, inout Agent agent, uint target_agent_index, float dt)
{
    Unit unit = units[tower.cpu_id];
    bool is_focused = getBit(unit.status, FOCUSED_UNIT_STATUS_BIT_OFFSET);
    bool is_building = isStatusSet(tower, TOWER_STATUS_BUILDING);
    bool is_fighting = !is_building && getMotionState(agent.status) == AGENT_STATE_FIGHTING;
    bool shoots = (target_agent_index != NULL_AGENT_ID);
    
    vec2 radius_angle = getRadiusAngle(agent);
    float agent_radius = radius_angle.x;
    float angle = radius_angle.y;
    vec2 agent_orient = vec2(cos(angle), sin(angle));

    vec2 target_dr = normalize(agents[target_agent_index].pos - agent.pos);
    float projectile_speed = 0.5f;
    
    if(!is_fighting)
    {
        agent.status = setMotionState(agent.status, AGENT_STATE_TURNING);
        return;
    }

    float attack_speed =  getAttackSpeed(agent);
    tower.action_time += u_dt * (attack_speed / 60.f); //! drive animation

    if(!shoots)
    {
        agent.status = setMotionState(agent.status, AGENT_STATE_TURNING);
        return;
    }
    agent.action_time += u_dt;
    uint spawned_count = uint(floor((agent.action_time + u_dt) * attack_speed) - floor(agent.action_time * attack_speed)); 
    for(int i = 0; i < spawned_count; ++i)
    {
        Projectile new_projectile;
        new_projectile.pos            = agent.pos + agent_orient * agent_radius * 0.8;
        new_projectile.vel            = randDir(agent_orient, 0.3, vec2(u_time, u_time*4.42141 + float(i)*12.123)) * projectile_speed;
        new_projectile.target_id      = NULL_AGENT_ID;
        new_projectile.status         = 0;
        new_projectile.shooter_agent_id = tower.agent_id;
        new_projectile.team_id        = getTeamId(agent);
        new_projectile.damage         = getDamage(agent);
        new_projectile.radius         = 0.0030f;
        new_projectile.lifetime       = 1.0*getRange(agent) / projectile_speed;
        new_projectile.type           = FIRE_PROJECTILE_TYPE;
        setHitPoints(new_projectile, u_flame_upgrades.projectile_hit_points);
        setSplitCount(new_projectile, 0u);
        setStatus(new_projectile, COLLIDES_WITH_AGENTS_PROJECTILE_STATUS_BIT);
        // setStatus(new_projectile, NO_HITPOINT_LOSS_ON_HIT_PROJECTILE_STATUS_BIT);
        setStatus(new_projectile, PASSES_WALLS_PROJECTILE_STATUS_BIT);

        setStatus(new_projectile, BURN_ON_HIT_PROJECTILE_STATUS_BIT);
        setStatus(new_projectile, PUSHES_ENEMIES_PROJECTILE_STATUS_BIT);
        setPushForce(new_projectile, u_flame_upgrades.push_force);
        setBurnDamage(new_projectile, u_flame_upgrades.burn_damage);
        setBurnDuration(new_projectile, u_flame_upgrades.burn_duration);
            
        uint new_proj_id = atomicAdd(new_projectiles_count, 1u);
        new_projectiles[new_proj_id] = new_projectile;
    }
    spawnParticlesOnShootingFlame(agent);
}
#endif //UPDATE

#ifdef DRAW
#line 158 33 
void drawFlameTower(in Tower tower, in vec2 agent_pos, in float agent_radius, in float agent_angle)
{
    vec2 agent_orient = vec2(cos(agent_angle), sin(agent_angle));

    float animated_scale = agent_radius * tower.anim_scale;
    vec4 gun_color = vec4(2., 2., 2.1, 2.);
    
    ShapeVertexAttributes tower_va;
    tower_va.pos = agent_pos;
    tower_va.scale = vec2(agent_radius);
    tower_va.scale2 = vec2(agent_radius, animated_scale);
    tower_va.corner_radius = tower_va.scale.x/8.f;
    tower_va.angle = agent_angle;
    tower_va.outline_color = vec4(gun_color.rgb + vec3(9., 1., 0.) * tower.anim_offset, 1.);
    tower_va.color = vec4(gun_color.rgb*0.03, 1.);
    tower_va.outline_width = agent_radius * (0.15f + tower.anim_offset * 0.7);
    tower_va.smooth_factor = agent_radius * (0.15f + tower.anim_offset * 0.9);
    tower_va.depth = getDepth(agent_pos, u_depth_scale);
    tower_va.shape_type = TRI_SHAPE_TYPE;
    uint new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;
    
    tower_va.pos = agent_pos + vec2(0., -agent_radius*0.23f);
    tower_va.outline_color = vec4(vec3(0.), 1.);
    tower_va.color = vec4(vec3(0.), 1.);
    tower_va.depth = getDepth(agent_pos, u_depth_scale) + 2u;
    new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;
    
    vec3 base_color =  vec3(0,1.5,0.5);
    tower_va.pos = agent_pos;
    tower_va.scale = vec2(1.1*agent_radius);
    tower_va.scale2 = vec2(0.9*agent_radius, 0.9*agent_radius);
    tower_va.corner_radius = tower_va.scale.x/4.f;
    tower_va.angle = 0.;
    tower_va.outline_color = vec4(base_color, 1.);
    tower_va.color = vec4(vec3(0.), 1.);
    tower_va.outline_width = agent_radius * (0.25f);
    tower_va.smooth_factor = agent_radius * (0.15f);
    tower_va.depth = getDepth(agent_pos, u_depth_scale)+2u;
    tower_va.shape_type = RECT_SHAPE_TYPE;
    new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;

    tower_va.pos = agent_pos - vec2(0., CONFIG_TILE_DIM * 0.15);
    tower_va.outline_color = vec4(vec3(0.), 1.);
    tower_va.depth = getDepth(agent_pos, u_depth_scale)+3u;
    new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;
}
#endif //DRAW


#endif // TOWER_FLAME_H