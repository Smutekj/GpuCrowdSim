#ifndef TOWER_LIGHT_H
#define TOWER_LIGHT_H

#line 5 __FILE__ 

#ifdef UPDATE_ANIM

#endif //UPDATE_ANIM

#ifdef UPDATE
void updateLightTower(inout Tower tower, inout Agent agent, uint agent_id, uint target_agent_index, float dt)
{
}
#endif //UPDATE

#ifdef DRAW
#line 18 36
void drawLightTower(in Tower tower, in vec2 agent_pos, in float agent_radius, in float agent_angle)
{
    vec2 agent_orient = vec2(cos(agent_angle), sin(agent_angle));

    float animated_radius =  agent_radius;
    vec4 gun_colors = vec4(2.1, 2.1, 2.1, 1.0);
    //! shadow
    ShapeVertexAttributes tower_va;
    tower_va.pos = agent_pos + vec2(0., -agent_radius*0.23f);
    tower_va.scale = vec2(animated_radius, animated_radius);
    tower_va.scale2 = vec2(animated_radius*0.8f, animated_radius*0.8f);
    tower_va.corner_radius = tower_va.scale.x/2.f;;
    tower_va.angle = agent_angle;
    tower_va.outline_color = vec4(gun_colors.rgb, 1.);
    tower_va.color = vec4(gun_colors.rgb*0.03, 1.);
    tower_va.outline_width = animated_radius * 0.35f;
    tower_va.smooth_factor = animated_radius * 0.15f;
    tower_va.depth = getDepth(agent_pos, u_depth_scale) + 1u;
    tower_va.shape_type = RECT_SHAPE_TYPE;
    uint new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;

    //! tower itself
    tower_va.pos = agent_pos;
    tower_va.outline_color = vec4(1.);
    tower_va.color = vec4(gun_colors.rgb*0.03, 1.0);
    tower_va.depth = getDepth(agent_pos, u_depth_scale);
    new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;
}
#endif //DRAW


#endif // TOWER_LIGHT_H