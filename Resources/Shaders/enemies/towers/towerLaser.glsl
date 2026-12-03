#ifndef TOWER_LASER_H
#define TOWER_LASER_H



#ifdef UPDATE_ANIM
#include "animUtils.glsl"

#line 23 6

TowerPose getLaserTargetPose(uint state, float state_time, float action_time, float anim_period)
{
    TowerPose p;
    if(state == ANIM_STATE_FIGHTING)
    {
        p.offset = peak(action_time, 0., anim_period*0.1, anim_period*0.6, 1.);
        p.scale  = mix(0.9, 1.0, p.offset);
    }
    else if(state == ANIM_STATE_BUILDING)
    {
        float t = clamp(state_time / BUILDING_BUILD_TIME, 0., 1.);
        p.offset = 0.;
        p.scale  = 0.9 * backOut(t);   
    }
    else // IDLE
    {
        p.offset = 0.;
        p.scale  = 0.9;
    }
    return p;
}
void updateLaserTowerAnim(inout Tower tower, uint requested_anim_state, float anim_period, float dt)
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

    TowerPose target = getLaserTargetPose(tower.anim_state, tower.anim_state_time,
                                     tower.action_time, anim_period);

    float t = clamp(tower.anim_blend_time / ANIM_BLEND_DURATION, 0., 1.);
    t = t*t*(3. - 2.*t); // smoothstep

    tower.anim_offset = mix(tower.anim_offset_at_change, target.offset, t);
    tower.anim_scale  = mix(tower.anim_scale_at_change,  target.scale,  t);
}
#endif //UPDATE_ANIM

#ifdef UPDATE
void updateLaserTower(inout Tower tower, inout Agent agent, uint target_agent_index, float dt)
{
    vec2 radius_angle = getRadiusAngle(agent);
    float agent_radius = radius_angle.x;
    float agent_angle = radius_angle.y;
    vec2 agent_orient = vec2(cos(agent_angle), sin(agent_angle));

    Unit unit = units[tower.cpu_id];
    bool is_focused = getBit(unit.status, FOCUSED_UNIT_STATUS_BIT_OFFSET);
    bool is_building = isStatusSet(tower, TOWER_STATUS_BUILDING);
    bool is_fighting = !is_building && getMotionState(agent.status) == AGENT_STATE_FIGHTING;
    vec2 start_pos = agent.pos;
    vec2 target_pos = is_focused ? unit.focus_center : agent.pos + agent_orient; 
    vec2 dir = normalize(target_pos - agent.pos);
    vec2 end_pos  = agent.pos + getRange(agent) * dir;//agents[target_agent_index].pos;
    bool shoots = (target_agent_index != NULL_AGENT_ID) && is_fighting;

    float attack_speed = getAttackSpeed(agent);
    float attack_cooldown = 1./attack_speed;
    agent.action_time += dt;
    if(is_fighting)
    {
        tower.action_time += dt;
        if(tower.action_time > dt && agent.action_time > attack_cooldown)
        {
            agent.action_time = 0.f;
            tower.action_time = 0.f;
            setMotionState(agent.status, AGENT_STATE_TURNING);

            //! create attack
            Beam new_beam;
            new_beam.start_pos          = start_pos + agent_orient * agent_radius * 0.7;
            new_beam.dir                = dir;
            new_beam.beam_length        = 0.;
            new_beam.width              = CONFIG_TILE_DIM;
            new_beam.status             = 0;
            new_beam.team_id            = getTeamId(agent);
            new_beam.damage             = getDamage(agent);
            new_beam.lifetime           = 0.6;
            new_beam.age                = 0.0;
            new_beam.length_grow_speed  = distance(end_pos, start_pos) / 0.05;
            new_beam.max_beam_length    = 10.f * CONFIG_TILE_DIM;
            new_beam.owner_agent_id     = tower.agent_id;
            setStatus(new_beam, PASSES_WALLS_BEAM_STATUS_BIT);
            setStatus(new_beam, DIES_WITH_OWNER_BEAM_STATUS_BIT);
            
            uint new_spot = atomicAdd(beams_alive_out_count, 1u);
            beams_alive_out[new_spot] = new_beam;
        }
    }
}
#endif

#ifdef DRAW

#line 114 25
void drawLaserTower(in Tower tower, in vec2 agent_pos, in float agent_radius, in float agent_angle)
{
    vec2 agent_orient = vec2(cos(agent_angle), sin(agent_angle));

    float x_offset = tower.anim_offset;
    float animated_scale = agent_radius * tower.anim_scale; //mix(agent_radius*0.9, agent_radius*1., x_offset);
    
    vec2 pos = agent_pos - x_offset * agent_orient * agent_radius * 0.3f;
    vec4 gun_color = vec4(5., 4., 5.1 + x_offset * 10.f, 1.5);
    // if(isStatusSet(tower, TOWER_STATUS_LOOKS_AT_TARGET))
    // {
    //     gun_color = vec4(0,1,0,1);
    // }
    ShapeVertexAttributes tower_va;
    tower_va.pos = pos - animated_scale * 0.2 * agent_orient;
    tower_va.scale = vec2(animated_scale, animated_scale);
    tower_va.scale2 = vec2(animated_scale*0.8, animated_scale * 0.5);
    tower_va.corner_radius = tower_va.scale.x/4.f;
    tower_va.angle = agent_angle;
    tower_va.outline_color =  vec4(gun_color.rgb, 1.);
    tower_va.color = vec4(gun_color.rgb*(0.01), 1.);
    tower_va.outline_width = agent_radius * (0.15f + x_offset * 0.4f);
    tower_va.smooth_factor = agent_radius * (0.25f + x_offset * 0.4f);
    tower_va.depth = getDepth(agent_pos, u_depth_scale);
    tower_va.shape_type = RECT_SHAPE_TYPE;
    uint new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;
    
    //! dropdown shadow
    tower_va.pos += vec2(0., -agent_radius * 0.23);
    tower_va.outline_color =  vec4(gun_color.rgb * 0.01, 1.);
    tower_va.color = vec4(gun_color.rgb*(0.01), 1.);
    tower_va.smooth_factor = agent_radius * (0.25f);
    tower_va.depth = getDepth(agent_pos, u_depth_scale) + 2u;
    new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;
    
    tower_va.pos = pos + tower_va.scale.x * 0.6 * agent_orient;
    tower_va.scale = vec2(animated_scale*0.8, animated_scale*0.8);
    tower_va.scale2 = vec2(animated_scale*0.5, animated_scale * 0.2);
    tower_va.corner_radius = tower_va.scale2.x/4.f;
    tower_va.outline_width = agent_radius * (0.15f + x_offset * 0.4f);
    tower_va.outline_color =  vec4(gun_color.rgb, 1.);
    tower_va.smooth_factor = agent_radius * (0.25f + x_offset * 0.4f);
    tower_va.depth = getDepth(agent_pos, u_depth_scale) + 1u;
    new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;
    
    tower_va.pos += vec2(0., -agent_radius * 0.23);
    tower_va.outline_color =  vec4(gun_color.rgb * 0.01, 1.);
    tower_va.color = vec4(gun_color.rgb*(0.01), 1.);
    tower_va.smooth_factor = agent_radius * (0.05f);
    tower_va.depth = getDepth(agent_pos, u_depth_scale) + 3u;
    new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;

}
#endif

#endif // TOWER_LASER_H