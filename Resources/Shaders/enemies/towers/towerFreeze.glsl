#ifndef TOWER_FREEZE_H
#define TOWER_FREEZE_H

#line 5 __FILE__ 

#ifdef UPDATE_ANIM

float freezeRecoil(float t,  float time_scale, float amplitude)
{
    const float KICK_TIME = 0.15;
    const float DAMPING   = 2.0;
    const float SPRING    = 8.0;

    // Convert real time to animation time
    t /= max(time_scale, 0.0001);

    // Phase 1: fast ease-out kick (0 -> 1)
    float k = clamp(t / KICK_TIME, 0.0, 1.0);
    float kick = 0.5*(1. - pow(1.0 - k, 3.0));

    // Phase 2: damped spring return (1 -> 0, small overshoot)
    float r = max(t - KICK_TIME, 0.0);
    float oscillations = exp(-DAMPING * r) * cos(SPRING * r);
    float ret = (kick) *oscillations;

    return amplitude * (t < KICK_TIME ? kick : ret);
}

TowerPose getFreezeTargetPose(uint state, float state_time, float action_time, float anim_period)
{
    TowerPose p;
    if(state == ANIM_STATE_FIGHTING)
    {
        float t0 = anim_period * 0.0;
        float t1 = anim_period * 0.1;
        float t2 = anim_period * 0.5;

        p.offset = peak(action_time, t0, t1, t2, 1.);
        p.scale  = 1. + freezeRecoil(action_time, 0.4*anim_period, 1.);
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

void updateFreezeTowerAnim(inout Tower tower, uint requested_anim_state, float anim_period, float dt)
{
    float blend_durations[3];
    blend_durations[ANIM_STATE_FIGHTING] = 0.1;
    blend_durations[ANIM_STATE_BUILDING] = ANIM_BLEND_DURATION;
    blend_durations[ANIM_STATE_IDLE] = ANIM_BLEND_DURATION;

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

    TowerPose target = getFreezeTargetPose(tower.anim_state, tower.anim_state_time, tower.action_time, anim_period);

    float t = clamp(tower.anim_blend_time / blend_durations[requested_anim_state], 0., 1.);
    t = t*t*(3. - 2.*t); // smoothstep

    tower.anim_offset = mix(tower.anim_offset_at_change, target.offset, t);
    tower.anim_scale  = mix(tower.anim_scale_at_change,  target.scale,  t);
}
#endif //UPDATE_ANIME

#ifdef UPDATE 
void spawnParticlesOnFreezing(Agent agent)
{
    vec2 radius_angle = getRadiusAngle(agent);
    float agent_radius = radius_angle.x;
    float angle = radius_angle.y;
    vec2 agent_orient = vec2(cos(angle), sin(angle));

    ParticleSpawner spawner;
    setV1(spawner, 0.25);
    setV2(spawner, 0.0);
    spawner.pos = agent.pos;
    spawner.lifetime = 0.52;
    spawner.particle_lifetime = 0.5;
    spawner.particle_lifetime_spread = 0.0;
    spawner.color1 = vec4(0,1.8,3.5,1);
    spawner.color2 = vec4(0,0,1,1);
    spawner.scale = vec2(agent_radius/4.5f);
    spawner.size_spread = 0.0;
    spawner.spawn_rate = 100;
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
    bool is_building = isStatusSet(tower, TOWER_STATUS_BUILDING);
    bool is_fighting = !is_building && getMotionState(agent.status) == AGENT_STATE_FIGHTING;
    
    agent.action_time += dt;
    if(!is_fighting)
    {
        return;
    }

    //! shoot projectile
    float attack_speed = getAttackSpeed(agent);
    float attack_cooldown = 1. / attack_speed;

    tower.action_time += dt;
    if(tower.action_time > dt && agent.action_time > attack_cooldown)
    {
        agent.action_time = 0.f;
        tower.action_time = 0.f;
        setMotionState(agent.status, AGENT_STATE_TURNING);
        float range = getRange(agent);
       
        
        RadialAreaEffect freeze;
        freeze.pos = agent.pos;
        freeze.owner_agent_id   = tower.agent_id;
        freeze.applier.applier_agent_id = tower.agent_id;
        float lifetime = 0.3f;
        setLifetime(freeze, lifetime);
        setMaxRadius(freeze, getRange(agent));
        setRadius(freeze, 0.);
        setRadiusSpeed(freeze, getRange(agent)/lifetime);
        setAngle(freeze, 0.);
        setAngleSpeed(freeze, 0.);
        setMinAngle(freeze, -3.14159265359);
        setMaxAngle(freeze, 3.14159265359);
        setAngleSpread(freeze, 3.14159265359);
        setStatusHelper(freeze, 0u); 
        setStatusBit(freeze, DIES_WITH_OWNER_AREA_STATUS_BIT); 
        setDamage(freeze.applier, 0.);
        setInstantDamage(freeze.applier, 1.);
        setType(freeze.applier, SLOW_AREA_EFFECT_TYPE);
        setTeamId(freeze.applier, getTeamId(agent));
        setDuration(freeze.applier, 1.5);
        setStatusValue1(freeze.applier, 0.2);
        setStatusValue2(freeze.applier, 0.);
        
        uint new_area_slot = atomicAdd(radial_area_effects_alive_out_count, 1u);
        radial_area_effects_alive_out[new_area_slot] = freeze;
        
        spawnParticlesOnFreezing(agent);
    }
}
#endif //UPDATE

#ifdef DRAW
#line 165 35 
void drawFreezeTower(in Tower tower, in vec2 agent_pos, in float agent_radius, in float agent_angle)
{
    vec2 agent_orient = vec2(cos(agent_angle), sin(agent_angle));

    float color_factor = tower.anim_offset;
    float animated_radius = agent_radius * tower.anim_scale;

    vec4 gun_colors = vec4(1.1, 1.0, 1.2, 1.0);
    ShapeVertexAttributes tower_va;
    tower_va.pos = agent_pos + vec2(0., -agent_radius*0.23f);
    tower_va.scale = vec2(animated_radius*1.0);
    tower_va.scale2 = vec2(animated_radius*0.8);
    tower_va.corner_radius = tower_va.scale2.x;
    tower_va.angle = agent_angle;
    tower_va.outline_color = vec4(gun_colors.rgb*0.03, 1.);
    tower_va.color = vec4(gun_colors.rgb*0.03, 0.);
    tower_va.outline_width = animated_radius * 0.35f;
    tower_va.smooth_factor = animated_radius * 0.15f;
    tower_va.depth = getDepth(agent_pos, u_depth_scale) + 2u;
    tower_va.shape_type = RECT_SHAPE_TYPE;
    uint new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;
    tower_va.pos = agent_pos + vec2(0., 0.);

    tower_va.pos = agent_pos;
    tower_va.scale = vec2(animated_radius);
    tower_va.scale2 = vec2(animated_radius*0.8);
    tower_va.corner_radius = tower_va.scale2.x;
    tower_va.angle = agent_angle;
    tower_va.outline_color = vec4(gun_colors.rgb + vec3(0.,2.,5.) * color_factor, 1.);
    tower_va.color = vec4(gun_colors.rgb*0.01f, 1.);
    tower_va.outline_width = animated_radius * (0.35f + 0.4 * color_factor);
    tower_va.smooth_factor = animated_radius * (0.15f + 0.4 * color_factor); 
    tower_va.depth = getDepth(agent_pos, u_depth_scale) + 0u;
    new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;
}
#endif //DRAW


#endif // TOWER_FREEZE_H