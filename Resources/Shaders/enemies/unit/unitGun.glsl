#ifndef UNIT_GUN_H
#define UNIT_GUN_H

#ifdef UPDATE 

#line 7 16

const float UNIT_GUN_FIRE_STAGE = 0.35;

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

UnitPose getGunTargetPose(uint state, float state_time, float action_time, float anim_period)
{
    UnitPose p;
    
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

void updateGunUnitAnim(inout UnitGpu unit, uint requested_anim_state, float anim_period, float dt)
{
    unit.anim_state_time += dt;
    unit.anim_blend_time += dt;

    if(requested_anim_state != unit.anim_state)
    {
        // Snapshot what's on screen right now, so interrupted blends stay smooth.
        unit.anim_offset_at_change = unit.anim_offset;
        unit.anim_scale_at_change  = unit.anim_scale;
        unit.anim_state       = requested_anim_state;
        unit.anim_state_time  = 0.;
        unit.anim_blend_time  = 0.;
    }

    UnitPose target = getGunTargetPose(unit.anim_state, unit.anim_state_time,
                                       unit.attack_anim_time, anim_period);

    float t = clamp(unit.anim_blend_time / ANIM_BLEND_DURATION, 0., 1.);
    t = t*t*(3. - 2.*t); // smoothstep

    unit.anim_offset = mix(unit.anim_offset_at_change, target.offset, t);
    unit.anim_scale  = mix(unit.anim_scale_at_change, target.scale,  t);
}

float rand(vec2 seed)
{
    return fract(sin(dot(seed, vec2(12.9898, 78.233))) * 43758.5453);
}

void spawnParticlesOnShootingGun(Agent agent)
{
    vec2 radius_angle = getRadiusAngle(agent);
    float agent_radius = radius_angle.x;
    float angle = radius_angle.y;
    vec2 agent_orient = vec2(cos(angle), sin(angle));

    ParticleSpawner spawner;
    setV1(spawner, 0.25);
    setV2(spawner, 0.0);
    spawner.pos = agent.pos + agent_orient * agent_radius;
    spawner.lifetime = 0.02;
    spawner.particle_lifetime = 0.5;
    spawner.particle_lifetime_spread = 0.0;
    spawner.color1 = vec4(0,1.2,0.5,1);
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

void updateGunUnit(inout UnitGpu unit, inout Agent agent, uint agent_id, uint target_agent_index, float dt)
{
    bool is_fighting = getMotionState(agent.status) == AGENT_STATE_FIGHTING;

    float attack_speed = 5.*getAttackSpeed(agent);
    float animation_period = 1./attack_speed;
    agent.action_time += dt;
    if(is_fighting && target_agent_index != NULL_AGENT_ID)
    {
        float fire_time = animation_period * UNIT_GUN_FIRE_STAGE;
        if(unit.attack_anim_time >= fire_time && agent.action_time >= animation_period)
        {
            agent.action_time = 0.f;
            agent.status = setMotionState(agent.status, AGENT_STATE_TURNING);
            unit.attack_anim_time = 0.f;

            vec2 target_dr = normalize(agents[target_agent_index].pos - agent.pos);
            
            float angle = 0.2*(2.*rand(vec2(dot(agent.pos, agent.vel), u_time))-1.);
            mat2 rot = mat2(cos(angle), sin(angle), -sin(angle), cos(angle));
            
            float projectile_speed = 0.6;
            Projectile new_projectile;
            new_projectile.pos            = agent.pos;
            new_projectile.vel            = (rot*target_dr) * projectile_speed;
            new_projectile.shooter_agent_id  = agent_id;
            new_projectile.target_id      = encodeId(target_agent_index, getGeneration(agents[target_agent_index]));
            new_projectile.status         = 0u;
            new_projectile.team_id        = getTeamId(agent);
            new_projectile.damage         = getDamage(agent);
            new_projectile.radius         = 0.05*getRadius(agent);
            setHitPoints(new_projectile, 1u);
            setSplitCount(new_projectile, 3u);
            setStatus(new_projectile, PASSES_WALLS_PROJECTILE_STATUS_BIT);
            new_projectile.type           = BASIC_PROJECTILE_TYPE;
            new_projectile.lifetime       = 5.*getRange(agent) / projectile_speed;
            
            uint new_proj_id = atomicAdd(new_projectiles_count, 1u);
            new_projectiles[new_proj_id] = new_projectile;
            
            spawnParticlesOnShootingGun(agent);
            
            Event e;
            e.pos = agent.pos;
            e.type = GUN_PROJECTILE_SHOT_EVENT_TYPE;
            pushEvent(e);

        }
    }
}
#endif //UPDATE

#ifdef DRAW

#line 172 __FILE__

void drawGunUnit(in UnitGpu unit, in Agent agent)
{
    vec2 radius_angle = getRadiusAngle(agent);
    float agent_radius = radius_angle.x;
    float agent_angle = radius_angle.y;
    vec2 agent_orient = vec2(cos(agent_angle), sin(agent_angle));

    float recoil = agent_radius * unit.anim_offset;
    float animated_radius = agent_radius * unit.anim_scale;
    vec4 gun_colors = vec4(1.1, 1.1, 1.3, 1.0);

    //! shadow
    ShapeVertexAttributes unit_va;
    unit_va.pos = agent.pos ;
    unit_va.scale = vec2(animated_radius);
    unit_va.scale2 = vec2(animated_radius*0.8f, animated_radius*0.8);
    unit_va.corner_radius = unit_va.scale2.x;
    unit_va.angle = agent_angle;
    unit_va.outline_color = vec4(gun_colors.rgb*0.03, 1.);
    unit_va.color = vec4(gun_colors.rgb*0.03, 1.);
    unit_va.outline_width = animated_radius * 0.35f;
    unit_va.smooth_factor = animated_radius * 0.15f;
    unit_va.depth = getDepth(agent.pos, u_depth_scale)+2u;
    unit_va.shape_type = RECT_SHAPE_TYPE;
    uint new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = unit_va;

    //! unit itself
    unit_va.pos = agent.pos + vec2(0., 0.33*agent_radius);
    unit_va.outline_color = gun_colors;
    unit_va.color = vec4(gun_colors.rgb*0.03, 1.0);
    unit_va.depth = getDepth(agent.pos, u_depth_scale);
    new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = unit_va;
    
    // unit_va.scale2      = 
    // unit_va.shape_type  = OCTAGON_SHAPE_TYPE;
    // unit_va.value2      = CROSS_SHAPE_TYPE;
    // unit_va.value1      = round(abs(mod(u_time, 2.) - 2.*0.5)*65536.);
    // new_slot = atomicAdd(shapes_alive_in_count, 1u);
    // shapes_alive_in[new_slot] = unit_va;

    //! gun 
    vec2 gun_orient = agent_orient; //vec2(cos(unit.angle), sin(unit.angle));
    ShapeVertexAttributes gun_va = unit_va;
    gun_va.depth += 1u;
    gun_va.pos = unit_va.pos + gun_orient * unit_va.scale.x*0.4f;
    gun_va.pos += recoil * agent_orient;
    gun_va.scale = vec2(agent_radius);
    gun_va.scale2 = vec2(agent_radius*0.8f, agent_radius * 0.2f);
    gun_va.angle = agent_angle;
    gun_va.outline_width = agent_radius*0.2f;
    gun_va.corner_radius = agent_radius*0.1f;
    new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = gun_va;
}
#endif //DRAW


#endif // UNIT_GUN_H