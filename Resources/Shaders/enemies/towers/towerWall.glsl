#ifndef TOWER_WALL_H
#define TOWER_WALL_H

#line 5 __FILE__ 

#ifdef UPDATE_ANIM

#include "lygia/animation/easing.glsl"
#include "animUtils.glsl"

#line 11 10 


TowerPose getWallTargetPose(uint state, float state_time, float action_time, float anim_period)
{
    TowerPose p;
    // float anim_period = 0.8;
    // float t0 = anim_period * 0.0;
    // float t1 = anim_period * 0.2;
    // float t2 = anim_period * 0.7;
    // float t3 = anim_period * 1.0;
    // float time0 = clamp(agent.action_time - t0, 0., t1 - t0) / (t1 - t0);
    // float time1 = clamp(agent.action_time - t1, 0., t2 - t1) / (t2 - t1);
    // float time2 = clamp(agent.action_time - t2, 0., t3 - t2) / (t3 - t2);
    // float max_radius = agent_radius * 1.6;
    // float min_radius = agent_radius * 0.8;
    // float animated_radius1 = mix(agent_radius, max_radius, exponentialIn(time0));
    // float animated_radius2 = mix(max_radius, min_radius, linearIn(time1));
    // float animated_radius3 = mix(min_radius, agent_radius, linearIn(time2));
    // float animated_radius = rect(agent.action_time, t0, t1)  * animated_radius1 +
    //                         rect(agent.action_time, t1, t2)  * animated_radius2 +
    //                         step(t2, agent.action_time)  * animated_radius3
    //                         ;
    
    if(state == ANIM_STATE_FIGHTING)
    {
        p.offset = 0.;
        p.scale  = 1.;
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
void updateWallTowerAnim(inout Tower tower, uint requested_anim_state, float anim_period, float dt)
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

    TowerPose target = getWallTargetPose(tower.anim_state, tower.anim_state_time,
                                     tower.action_time, anim_period);

    float t = clamp(tower.anim_blend_time / ANIM_BLEND_DURATION, 0., 1.);
    t = t*t*(3. - 2.*t); // smoothstep

    tower.anim_offset = mix(tower.anim_offset_at_change, target.offset, t);
    tower.anim_scale  = mix(tower.anim_scale_at_change, target.scale,  t);
}

#endif //UPDATE_ANIM

#ifdef UPDATE 

void updateWallTower(inout Tower tower, inout Agent agent, uint agent_id, uint target_agent_index, float dt)
{
}
#endif //UPDATE

#ifdef DRAW

void drawWallTower(in Tower tower, in vec2 agent_pos, in float agent_radius, in float agent_angle)
{
    vec2 agent_orient = vec2(cos(agent_angle), sin(agent_angle));

    float animated_radius = agent_radius * tower.anim_scale;

    vec4 gun_colors = vec4(3.7, 3.7, 3.7, 1.0);
    ShapeVertexAttributes tower_va;
    tower_va.pos = agent_pos + vec2(0., -agent_radius*0.23f);
    tower_va.scale = vec2(animated_radius);
    tower_va.scale2 = vec2(animated_radius*0.96);
    tower_va.corner_radius = tower_va.scale.x/8.f;
    tower_va.angle = 0.f;
    tower_va.outline_color = vec4(gun_colors.rgb*0.1, 1.);
    tower_va.color = vec4(gun_colors.rgb*0.1, 1.);
    tower_va.outline_width = animated_radius * 0.35f;
    tower_va.smooth_factor = animated_radius * 0.05f;
    tower_va.depth = 1u;//uint(round(agent_pos.y * u_depth_scale));
    tower_va.shape_type = RECT_SHAPE_TYPE;
    uint new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;
    tower_va.pos = agent_pos + vec2(0., 0.);

    tower_va.pos = agent_pos;
    tower_va.scale = vec2(animated_radius);
    tower_va.corner_radius = tower_va.scale.x/4.f;
    tower_va.angle = 0.;
    tower_va.outline_color = gun_colors;
    tower_va.color = vec4(vec3(0.), 1.);//gun_colors;
    tower_va.outline_width = animated_radius * 0.35f;
    tower_va.smooth_factor = animated_radius * 0.15f; 
    tower_va.depth = uint(round(agent_pos.y * u_depth_scale)) + 1u;
    new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;
}
#endif //DRAW


#endif // TOWER_WALL_H