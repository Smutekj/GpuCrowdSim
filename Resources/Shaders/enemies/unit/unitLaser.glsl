#ifndef UNIT_LASER_H
#define UNIT_LASER_H



#ifdef UPDATE
#include "lygia/animation/easing.glsl"

#line 23 6

const float UNIT_LASER_FIRE_STAGE = 0.35;

UnitPose getLaserTargetPose(uint state, float state_time, float action_time, float anim_period)
{
    UnitPose p;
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
void updateLaserUnitAnim(inout UnitGpu unit, uint requested_anim_state, float anim_period, float dt)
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

    UnitPose target = getLaserTargetPose(unit.anim_state, unit.anim_state_time,
                                     unit.attack_anim_time, anim_period);

    float t = clamp(unit.anim_blend_time / ANIM_BLEND_DURATION, 0., 1.);
    t = t*t*(3. - 2.*t); // smoothstep

    unit.anim_offset = mix(unit.anim_offset_at_change, target.offset, t);
    unit.anim_scale  = mix(unit.anim_scale_at_change,  target.scale,  t);
}


void updateLaserUnit(inout UnitGpu unit, inout Agent agent, uint agent_id, uint target_agent_index, float dt)
{
    vec2 radius_angle = getRadiusAngle(agent);
    float agent_radius = radius_angle.x;
    float agent_angle = radius_angle.y;
    vec2 agent_orient = vec2(cos(unit.angle), sin(unit.angle));

    uint unit_status = units[unit.cpu_id].status;
    bool is_focused = getBit(unit_status, FOCUSED_UNIT_STATUS_BIT_OFFSET);
    bool is_fighting = getMotionState(agent.status) == AGENT_STATE_FIGHTING;
    vec2 start_pos = agent.pos;
    vec2 target_pos = agent.pos + agent_orient; 
    vec2 dir = normalize(target_pos - agent.pos);
    vec2 end_pos  = agent.pos + getRange(agent) * dir;//agents[target_agent_index].pos;

    float attack_speed = getAttackSpeed(agent);
    agent.action_time += dt;
    if(is_fighting && target_agent_index != NULL_AGENT_ID)
    {
        float animation_period = 1. / attack_speed;
        float fire_time = animation_period * UNIT_LASER_FIRE_STAGE;
        if(unit.attack_anim_time >= fire_time && agent.action_time >= animation_period)
        {
            agent.action_time = 0.;
            unit.attack_anim_time = 0.f;
            agent.status = setMotionState(agent.status, AGENT_STATE_TURNING);

            //! create attack
            Beam new_beam;
            new_beam.start_pos          = start_pos + agent_orient * agent_radius * 1.2;
            new_beam.dir                = dir;
            new_beam.beam_length        = 0.;
            new_beam.entity_id          = agent_id;
            new_beam.width              = CONFIG_TILE_DIM;
            new_beam.status             = 0;
            new_beam.team_id            = getTeamId(agent);
            new_beam.damage             = getDamage(agent);
            new_beam.lifetime           = 0.6;
            new_beam.age                = 0.0;
            new_beam.length_grow_speed  = distance(end_pos, start_pos) / 0.05;
            new_beam.max_beam_length    = 10.f * CONFIG_TILE_DIM;
            
            uint new_spot = atomicAdd(beams_alive_out_count, 1u);
            beams_alive_out[new_spot] = new_beam;
        }

    }
}
#endif

#ifdef DRAW

void drawLaserUnit(inout UnitGpu unit, in Agent agent)
{
    vec2 agent_pos = agent.pos;
    vec2 radius_angle = getRadiusAngle(agent);
    float agent_radius = radius_angle.x;
    float agent_angle = radius_angle.y;
    vec2 agent_orient = vec2(cos(agent_angle), sin(agent_angle));

    float x_offset = unit.anim_offset;
    float animated_scale = agent_radius * unit.anim_scale; //mix(agent_radius*0.9, agent_radius*1., x_offset);
    
    bool is_fighting = getMotionState(agent.status) == AGENT_STATE_FIGHTING;
    
    vec2 pos = agent.pos - x_offset * agent_orient * agent_radius * 0.3f;
    vec4 gun_color = vec4(5., 4., 5.1 + x_offset * 10.f, 1.5);
    ShapeVertexAttributes unit_va;
    unit_va.pos = pos - animated_scale * 0.2 * agent_orient;
    unit_va.scale = vec2(animated_scale, animated_scale);
    unit_va.scale2 = vec2(animated_scale*0.8, animated_scale * 0.5);
    unit_va.corner_radius = unit_va.scale.x/4.f;
    unit_va.angle = agent_angle;
    unit_va.outline_color =  vec4(gun_color.rgb, 1.);
    unit_va.color = vec4(gun_color.rgb*(0.01), 1.);
    unit_va.outline_width = agent_radius * (0.15f + x_offset * 0.4f);
    unit_va.smooth_factor = agent_radius * (0.25f + x_offset * 0.4f);
    unit_va.depth = getDepth(agent_pos, u_depth_scale);
    unit_va.shape_type = RECT_SHAPE_TYPE;
    uint new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = unit_va;
    
    //! dropdown shadow
    unit_va.pos += vec2(0., -agent_radius * 0.23);
    unit_va.outline_color =  vec4(gun_color.rgb * 0.01, 1.);
    unit_va.color = vec4(gun_color.rgb*(0.01), 1.);
    unit_va.smooth_factor = agent_radius * (0.25f);
    unit_va.depth = getDepth(agent_pos, u_depth_scale) + 2u;
    new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = unit_va;
    
    unit_va.pos = pos + unit_va.scale.x * 0.6 * agent_orient;
    unit_va.scale = vec2(animated_scale*0.8, animated_scale*0.8);
    unit_va.scale2 = vec2(animated_scale*0.5, animated_scale * 0.2);
    unit_va.corner_radius = unit_va.scale2.x/4.f;
    unit_va.outline_width = agent_radius * (0.15f + x_offset * 0.4f);
    unit_va.outline_color =  vec4(gun_color.rgb, 1.);
    unit_va.smooth_factor = agent_radius * (0.25f + x_offset * 0.4f);
    unit_va.depth = getDepth(agent_pos, u_depth_scale) + 1u;
    new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = unit_va;
    
    unit_va.pos += vec2(0., -agent_radius * 0.23);
    unit_va.outline_color =  vec4(gun_color.rgb * 0.01, 1.);
    unit_va.color = vec4(gun_color.rgb*(0.01), 1.);
    unit_va.smooth_factor = agent_radius * (0.05f);
    unit_va.depth = getDepth(agent_pos, u_depth_scale) + 2u;
    new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = unit_va;
}
#endif

#endif // UNIT_LASER_H