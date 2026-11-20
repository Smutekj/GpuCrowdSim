#ifndef TOWER_MAIN_H
#define TOWER_MAIN_H

#line 5 __FILE__ 

#ifdef UPDATE_ANIM



TowerPose getMainTargetPose(uint state, float state_time, float action_time, float anim_period)
{
    TowerPose p;
    
    if(state == ANIM_STATE_FIGHTING)
    {
        p.offset = 0.;
        p.scale = 1.;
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
void updateMainTowerAnim(inout Tower tower, uint requested_anim_state, float anim_period, float dt)
{
    tower.action_time += dt;
    tower.action_time = mod(tower.action_time, 1.5);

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

    TowerPose target = getMainTargetPose(tower.anim_state, tower.anim_state_time,
                                     tower.action_time, anim_period);

    float t = clamp(tower.anim_blend_time / ANIM_BLEND_DURATION, 0., 1.);
    t = t*t*(3. - 2.*t); // smoothstep

    tower.anim_offset = mix(tower.anim_offset_at_change, target.offset, t);
    tower.anim_scale  = mix(tower.anim_scale_at_change, target.scale,  t);
}

#endif //UPDATE_ANIM

#ifdef UPDATE
void updateMainTower(inout Tower tower, inout Agent agent, uint agent_id, uint target_agent_index, float dt)
{
}
#endif //UPDATE

#ifdef DRAW
#line 20 34 
float heartBeat(float t, float period)
{
    float bump_start =  0.05 * period;
    float bump_width = 0.2 * period; 
    float bump_maximum = 0.3;

    float peak1_start = 0.3 * period;
    float peak1_width = 0.03 * period;
    float peak2_start = peak1_start + peak1_width;
    float peak2_width = 0.15 * period;
    float peak3_start = peak2_start + peak2_width;
    float peak3_width = 0.09 * period;

    float bump2_start =  peak3_start + peak3_width + 0.03 * period;
    float bump2_width = 0.2 * period; 
    float bump2_maximum = 0.4;

    //! first bump    
    float bump1 = bump(t, bump_start, bump_width, bump_maximum) ;

    //! sharp peaks
    float peak1 = peak(t, peak1_start, peak1_width, -0.2) ;
    float peak2 = peak(t, peak2_start, peak2_width, 1.) ;
    float peak3 = peak(t, peak3_start, peak3_width, -0.6) ;
      
    //! second bump
    float bump2 = bump(t, bump2_start, bump2_width, bump2_maximum);

    return bump1 + (peak1 + peak2 + peak3) + bump2;
}
void drawMainTower(in Tower tower, in vec2 agent_pos, in float agent_radius, in float agent_angle)
{
    vec2 agent_orient = vec2(cos(agent_angle), sin(agent_angle));

    float animated_radius =  agent_radius;

    vec4 gun_colors = vec4(1.0, 1.0, 1.0, 1.0);
    //! shadow
    ShapeVertexAttributes tower_va;
    tower_va.pos = agent_pos + vec2(0., -agent_radius*0.23f);
    tower_va.scale = vec2(animated_radius);
    tower_va.scale2 = vec2(animated_radius*0.8f, animated_radius*0.8f);
    tower_va.corner_radius = tower_va.scale.x/8.f;
    tower_va.angle = agent_angle;
    tower_va.outline_color = vec4(gun_colors.rgb*0.03, 1.);
    tower_va.color = vec4(gun_colors.rgb*0.03, 1.);
    tower_va.outline_width = animated_radius * 0.35f;
    tower_va.smooth_factor = animated_radius * 0.03f;
    tower_va.depth = getDepth(agent_pos, u_depth_scale) + 1u;
    tower_va.shape_type = OCTAGON_SHAPE_TYPE;
    uint new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;

    //! tower itself
    tower_va.pos = agent_pos;
    tower_va.outline_color = 1.3*gun_colors;
    tower_va.smooth_factor = animated_radius * 0.3f;
    tower_va.color = vec4(gun_colors.rgb*0.03, 1.0);
    tower_va.depth = getDepth(agent_pos, u_depth_scale);
    new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;
    
    float heart_scale = heartBeat(tower.action_time, 1.2);
    tower_va.pos = agent_pos;
    tower_va.angle = 0.;
    tower_va.outline_color = gun_colors;
    tower_va.smooth_factor = 0.15f;
    tower_va.color = vec4(gun_colors.rgb, 1.0);
    tower_va.scale = tower_va.scale2*(0.5 + 0.2 * heart_scale);
    tower_va.shape_type = HEART_SHAPE_TYPE;
    tower_va.depth -= 2u;
    new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;
}


#endif //DRAW


#endif // TOWER_MAIN_H