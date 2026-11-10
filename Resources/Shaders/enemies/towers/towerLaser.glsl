#ifndef TOWER_LASER_H
#define TOWER_LASER_H

#line 5 6

#ifdef UPDATE
void updateLaserTower(inout Tower tower, inout Agent agent, uint target_agent_index, float dt)
{
    vec2 radius_angle = getRadiusAngle(agent);
    float agent_radius = radius_angle.x;
    float agent_angle = radius_angle.y;
    vec2 agent_orient = vec2(cos(agent_angle), sin(agent_angle));

    Unit unit = units[tower.cpu_id];
    bool is_focused = getBit(unit.status, FOCUSED_UNIT_STATUS_BIT_OFFSET);
    bool is_fighting = getMotionState(agent.status) == AGENT_STATE_FIGHTING;
    vec2 start_pos = agent.pos;
    vec2 end_pos  = is_focused ? unit.focus_center : agents[target_agent_index].pos;
    bool shoots = (target_agent_index != NULL_AGENT_ID);

    if(!shoots)
    {
        return;
    }
    tower.action_time += dt;
    float attack_speed = getAttackSpeed(agent);
    if(tower.action_time >= 1. / attack_speed)
    {
        tower.action_time = 0.f;
        
        Beam new_beam;
        new_beam.start_pos          = start_pos + agent_orient * agent_radius * 0.7;
        new_beam.dir                = normalize(end_pos - start_pos);
        new_beam.beam_length        = 0.;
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
#endif

#ifdef DRAW
void drawLaserTower(in Tower tower, in Agent agent)
{
    vec2 radius_angle = getRadiusAngle(agent);
    float agent_radius = radius_angle.x;
    float agent_angle = radius_angle.y;
    vec2 agent_orient = vec2(cos(agent_angle), sin(agent_angle));

    float anim_period = 1. / getAttackSpeed(agent);
    float x_offset = peak(tower.action_time, 0., anim_period*0.1f, anim_period*0.6f, 1.);
    float animated_scale = mix(agent_radius*0.9, agent_radius*1., x_offset);
    
    vec2 pos = agent.pos - x_offset * agent_orient * agent_radius * 0.3f;
    vec4 gun_color = vec4(0., 4., 5.1 + x_offset * 10.f, 1.5);
    ShapeVertexAttributes tower_va;
    tower_va.pos = pos;
    // tower_va.scale = vec2(agent_radius);
    // tower_va.scale2 = vec2(agent_radius, animated_scale);
    tower_va.scale = vec2(animated_scale, 0.6 * animated_scale);
    tower_va.scale2 = vec2(agent_radius, agent_radius);
    tower_va.corner_radius = tower_va.scale.x/2.f;
    tower_va.angle = agent_angle;
    tower_va.outline_color = vec4(gun_color.rgb, 1.);
    tower_va.color = vec4(gun_color.rgb*0.1, 1.);
    tower_va.outline_width = agent_radius * (0.15f + x_offset * 0.8f);
    tower_va.smooth_factor = agent_radius * (0.25f + x_offset * 0.5f);
    tower_va.depth = 1u;//uint(round((agent.pos.y/(CONFIG_TILE_DIM*256.) * 100000.f)));
    tower_va.shape_type = RECT_SHAPE_TYPE;
    uint new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;
}
#endif

#endif // TOWER_LASER_H