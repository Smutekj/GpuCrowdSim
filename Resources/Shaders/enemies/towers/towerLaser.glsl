#ifndef TOWER_LASER_H
#define TOWER_LASER_H

#line 5 6

#ifdef UPDATE
void updateLaserTower(inout Tower tower, inout Agent agent, uint target_agent_index, float dt)
{
    Unit unit = units[tower.cpu_id];
    bool is_focused = getBit(unit.status, FOCUSED_UNIT_STATUS_BIT_OFFSET);
    bool is_fighting = getMotionState(agent.status) == AGENT_STATE_FIGHTING;
    vec2 start_pos = agent.pos;
    vec2 end_pos  = is_focused ? unit.focus_center : agents[target_agent_index].pos;
    bool shoots = is_focused || (is_fighting && target_agent_index != NULL_AGENT_ID);

    if(!shoots)
    {
        return;
    }
    tower.action_time += dt;
    if(tower.action_time >= 1. / agent.max_attack_speed)
    {
        tower.action_time = 0.f;
        
        Beam new_beam;
        new_beam.start_pos          = start_pos;
        new_beam.dir                = normalize(end_pos - start_pos);
        new_beam.beam_length        = 0.;
        new_beam.width              = CONFIG_TILE_DIM/2.f;
        new_beam.status             = 0;
        new_beam.team_id            = getTeamId(agent);
        new_beam.damage             = 10.*agent.max_damage;
        new_beam.lifetime           = 1.;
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

    float anim_period = 0.5;
    float expansion_time = anim_period * 0.7;
    float contraction_time = anim_period * 0.3;
    float agent_action_time = mod(agent.action_time, anim_period);
    float expand   = clamp(agent_action_time / expansion_time, 0., 1.);
    float contract = clamp((agent_action_time - expansion_time) / contraction_time, 0., 1.);
    float max_x_scale = agent_radius * 0.5;
    float min_x_scale = agent_radius * 0.3;
    float x_scale = mix(max_x_scale, min_x_scale, expand * (1. - contract));
    
    vec4 gun_color = vec4(0., 4., 5.1, 1.5);
    TriVertexAttributes tri;
    tri.world_pos = agent.pos;
    tri.radius = agent_radius;
    tri.angle = agent_angle;
    tri.scale = vec2(x_scale, agent_radius/1.f);
    tri.outline_color = gun_color;
    tri.color = gun_color * 0.2f;
    tri.outline_width = agent_radius * 9.90f;
    tri.status = 0u; //agent_motion_state == AGENT_STATE_FIGHTING ? 1u : 0u;
    tri.time = agent.action_time;
    uint new_slot = atomicAdd(tris_alive_in_count, 1u);
    tris_alive_in[new_slot] = tri; 

    tri.world_pos = agent.pos + vec2(0., -agent_radius*0.25f);
    tri.radius = agent_radius;
    tri.angle = agent_angle;
    tri.scale = vec2(x_scale, agent_radius/1.f);
    tri.outline_color = gun_color*0.5;
    tri.color = gun_color * 0.2f;
    tri.outline_width = agent_radius * 3.90f;
    tri.status = 0u; //agent_motion_state == AGENT_STATE_FIGHTING ? 1u : 0u;
    tri.time = agent.action_time;

    new_slot = atomicAdd(tris_alive_in_count, 1u);
    tris_alive_in[new_slot] = tri; 
}
#endif

#endif // TOWER_LASER_H