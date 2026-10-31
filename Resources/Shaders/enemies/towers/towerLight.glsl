#ifndef TOWER_LIGHT_H
#define TOWER_LIGHT_H

#line 5 __FILE__ 

#ifdef UPDATE 

void updateLightTower(inout Tower tower, inout Agent agent, uint agent_id, uint target_agent_index, float dt)
{
}
#endif //UPDATE

#ifdef DRAW
void drawLightTower(in Tower tower, in Agent agent)
{
    vec2 radius_angle = getRadiusAngle(agent);
    float agent_radius = radius_angle.x;
    float agent_angle = radius_angle.y;
    vec2 agent_orient = vec2(cos(agent_angle), sin(agent_angle));

    // float anim_period = 1.0/agent.max_attack_speed;
    // float t0 = anim_period * 0.0;
    // float t1 = anim_period * 0.2;
    // float t2 = anim_period * 0.7;
    // float t3 = anim_period * 1.0;
    // float time0 = clamp(agent.action_time - t0, 0., t1 - t0) / (t1 - t0);
    // float time1 = clamp(agent.action_time - t1, 0., t2 - t1) / (t2 - t1);
    // float time2 = clamp(agent.action_time - t2, 0., t3 - t2) / (t3 - t2);
    // float max_radius = agent_radius * 1.15;
    // float min_radius = agent_radius * 0.9;
    // float animated_radius1 = mix(agent_radius, max_radius, exponentialIn(time0));
    // float animated_radius2 = mix(max_radius, min_radius, linearIn(time1));
    // float animated_radius3 = mix(min_radius, agent_radius, linearIn(time2));
    float animated_radius =  agent_radius;
    // rect(agent.action_time, t0, t1)  * animated_radius1 +
    //                         rect(agent.action_time, t1, t2)  * animated_radius2 +
    //                         step(t2, agent.action_time)  * animated_radius3 ;

    vec4 gun_colors = vec4(2.1, 3.1, 0.1, 1.0);
    //! shadow
    ShapeVertexAttributes tower_va;
    tower_va.pos = agent.pos + vec2(0., -agent_radius*0.23f);
    tower_va.scale = vec2(animated_radius*0.8f, animated_radius*0.8f);
    tower_va.corner_radius = tower_va.scale.x/2.f;;
    tower_va.angle = agent_angle;
    tower_va.outline_color = vec4(gun_colors.rgb*0.3, 1.);
    tower_va.color = vec4(gun_colors.rgb*0.3, 0.);
    tower_va.outline_width = animated_radius * 0.35f;
    tower_va.smooth_factor = animated_radius * 0.15f;
    tower_va.depth = 1u;
    tower_va.shape_type = RECT_SHAPE_TYPE;
    uint new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;

    //! tower itself
    tower_va.pos = agent.pos;
    tower_va.outline_color = gun_colors;
    tower_va.color = vec4(gun_colors.rgb*0.3, 1.0);
    tower_va.depth = uint(round((agent.pos.y + agent.pos.x)/(CONFIG_TILE_DIM*256.) * 100000.f));
    new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;
}
#endif //DRAW


#endif // TOWER_LIGHT_H