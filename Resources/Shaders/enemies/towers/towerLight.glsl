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
;
    float animated_radius =  agent_radius;
    vec4 gun_colors = vec4(2.1, 2.1, 2.1, 1.0);
    //! shadow
    ShapeVertexAttributes tower_va;
    tower_va.pos = agent.pos + vec2(0., -agent_radius*0.23f);
    tower_va.scale = vec2(animated_radius, animated_radius);
    tower_va.scale2 = vec2(animated_radius*0.8f, animated_radius*0.8f);
    tower_va.corner_radius = tower_va.scale.x/2.f;;
    tower_va.angle = agent_angle;
    tower_va.outline_color = vec4(gun_colors.rgb, 1.);
    tower_va.color = vec4(gun_colors.rgb*0.03, 0.);
    tower_va.outline_width = animated_radius * 0.35f;
    tower_va.smooth_factor = animated_radius * 0.15f;
    tower_va.depth = 1u;
    tower_va.shape_type = RECT_SHAPE_TYPE;
    uint new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;

    //! tower itself
    tower_va.pos = agent.pos;
    tower_va.outline_color = vec4(1.);
    tower_va.color = vec4(gun_colors.rgb*0.03, 1.0);
    tower_va.depth = uint(round((agent.pos.y + agent.pos.x)/(CONFIG_TILE_DIM*256.) * 100000.f));
    new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;
}
#endif //DRAW


#endif // TOWER_LIGHT_H