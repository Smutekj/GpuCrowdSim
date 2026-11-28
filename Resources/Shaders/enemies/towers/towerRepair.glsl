#ifndef TOWER_REPAIR_H
#define TOWER_REPAIR_H

#line 5 __FILE__ 

#ifdef UPDATE_ANIM

TowerPose getRepairTargetPose(uint state, float state_time, float action_time, float anim_period)
{
    TowerPose p;
    if(state == ANIM_STATE_FIGHTING)
    {
        float anim = peak(action_time, 0., anim_period*0.5, anim_period, 1.);
        p.offset = 1.;
        p.scale  = mix(0.8, 1.2, anim);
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

void updateRepairTowerAnim(inout Tower tower, uint requested_anim_state, float anim_period, float dt)
{
    float blend_durations[3];
    blend_durations[ANIM_STATE_FIGHTING] = 3.;
    blend_durations[ANIM_STATE_BUILDING] = ANIM_BLEND_DURATION;
    blend_durations[ANIM_STATE_IDLE] = 3.;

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
#endif //UPDATE_ANIM

#ifdef UPDATE 
void spawnParticlesOnHealing(Agent agent)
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

void updateRepairTower(inout Tower tower, inout Agent agent, uint agent_id, uint target_agent_index, float dt)
{
    agent.status = setMotionState(agent.status, AGENT_STATE_CHASING);
    if(target_agent_index == NULL_AGENT_ID)
    {
        tower.action_time = 0.;
        agent.action_time = 0.;
        return;
    }
    
    tower.action_time += dt;
    agent.action_time += dt;
    float max_health = agents[target_agent_index].max_health;
    if(agents[target_agent_index].health >= max_health)
    {
        //! there is no need to heal -> reset target 
        agents[target_agent_index].health = max_health;
        agent.target_id = NULL_AGENT_ID; //! reset the target if we fully healed the unit
    }else{
        //! heal found target 
        atomicAdd(agent_modifiers[target_agent_index].health_healed, encodeDamage(getDamage(agent) * u_dt)); 
        agent.status = setMotionState(agent.status, AGENT_STATE_FIGHTING);
        spawnParticlesOnHealing(agents[target_agent_index]);
    }
    
}
#endif //UPDATE

#ifdef DRAW

#line 122 37
void drawRepairTower(in Tower tower, in vec2 agent_pos, in float agent_radius, in float agent_angle)
{
    vec2 agent_orient = vec2(cos(agent_angle), sin(agent_angle));
    
    float color_factor = tower.anim_offset;
    float animated_radius = agent_radius * tower.anim_scale;

    vec4 gun_colors = vec4(1.0, 1.2, 1.2, 2.0);
    ShapeVertexAttributes tower_va;
    tower_va.pos = agent_pos + vec2(0., -agent_radius*0.23f);
    tower_va.scale = vec2(animated_radius*1.0);
    tower_va.corner_radius = tower_va.scale.x*0.1f;
    tower_va.angle = agent_angle;
    tower_va.outline_color = vec4(gun_colors.rgb*0.3, 1.);
    tower_va.color = vec4(gun_colors.rgb*0.03, 1.);
    tower_va.outline_width = animated_radius * 0.35f;
    tower_va.smooth_factor = animated_radius * 0.15f;
    tower_va.depth = getDepth(agent_pos, u_depth_scale) + 2u;
    tower_va.shape_type = RECT_SHAPE_TYPE;
    // uint new_slot = atomicAdd(shapes_alive_in_count, 1u);
    // shapes_alive_in[new_slot] = tower_va;

    tower_va.pos = agent_pos;
    tower_va.scale = vec2(animated_radius);
    tower_va.scale2 = animated_radius * vec2(1., 0.4);
    tower_va.corner_radius = tower_va.scale.x*0.1f;
    tower_va.angle = agent_angle;
    tower_va.outline_color = vec4(gun_colors.rgb*(1. + color_factor) ,1.);
    tower_va.color = vec4(gun_colors.rgb*0.01f, 1.f);
    tower_va.outline_width = animated_radius * 0.15f;
    tower_va.smooth_factor = animated_radius * 0.05f; 
    tower_va.shape_type = CROSS_SHAPE_TYPE;
    tower_va.depth = getDepth(agent_pos, u_depth_scale);
    uint new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;
    
    tower_va.pos = agent_pos + vec2(0., -0.23 * agent_radius);
    tower_va.color = vec4(gun_colors.rgb*0.001f, 1.f);
    tower_va.outline_color = tower_va.color;
    tower_va.depth = getDepth(agent_pos, u_depth_scale) + 1u;
    new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;
    
    // bool is_fighting = getMotionState(agent.status) == AGENT_STATE_FIGHTING;
    // if(agent.target_id != NULL_AGENT_ID && is_fighting)
    // {
    //     //! tower is healing so draw healing beam
    //     BeamVertexAttribute beam;
    //     beam.color = vec4(0.,10.,1.,0.8);;
    //     beam.outline_color = vec4(0.,20.,3.,0.8);
    //     beam.start_pos = agent.pos;
    //     beam.end_pos = agents[decodeId(agent.target_id).id].pos;
    //     beam.width = CONFIG_TILE_DIM;
    //     beam.outline_width = CONFIG_TILE_DIM/4.f;
    //     beam.time = 0.;
        
    //     uint beam_slot = atomicAdd(beams_alive_in_count, 1u);
    //     beams_alive_in[beam_slot] = beam;
    // }
}
#endif //DRAW


#endif // TOWER_REPAIR_H