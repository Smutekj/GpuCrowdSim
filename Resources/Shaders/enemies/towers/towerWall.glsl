#ifndef TOWER_WALL_H
#define TOWER_WALL_H

#line 5 __FILE__ 

#ifdef UPDATE 
void spawnParticlesOnFreezing(Agent agent)
{
    vec2 radius_angle = getRadiusAngle(agent);
    float agent_radius = radius_angle.x;
    float angle = radius_angle.y;
    vec2 agent_orient = vec2(cos(angle), sin(angle));

    ParticleSpawner spawner;
    spawner.pos = agent.pos;
    spawner.lifetime = 0.52;
    spawner.particle_lifetime = 0.5;
    spawner.particle_lifetime_spread = 0.0;
    spawner.color1 = vec4(0,1.8,3.5,1);
    spawner.color2 = vec4(0,0,1,1);
    spawner.scale = vec2(agent_radius/4.5f);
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

void updateWallTower(inout Tower tower, inout Agent agent, uint agent_id, uint target_agent_index, float dt)
{
}
#endif //UPDATE

#ifdef DRAW

void drawWallTower(in Tower tower, in Agent agent)
{
    vec2 radius_angle = getRadiusAngle(agent);
    float agent_radius = radius_angle.x;
    float agent_angle = radius_angle.y;
    vec2 agent_orient = vec2(cos(agent_angle), sin(agent_angle));
    
    float anim_period = 0.8;
    float t0 = anim_period * 0.0;
    float t1 = anim_period * 0.2;
    float t2 = anim_period * 0.7;
    float t3 = anim_period * 1.0;
    float time0 = clamp(agent.action_time - t0, 0., t1 - t0) / (t1 - t0);
    float time1 = clamp(agent.action_time - t1, 0., t2 - t1) / (t2 - t1);
    float time2 = clamp(agent.action_time - t2, 0., t3 - t2) / (t3 - t2);
    float max_radius = agent_radius * 1.6;
    float min_radius = agent_radius * 0.8;
    float animated_radius1 = mix(agent_radius, max_radius, exponentialIn(time0));
    float animated_radius2 = mix(max_radius, min_radius, linearIn(time1));
    float animated_radius3 = mix(min_radius, agent_radius, linearIn(time2));
    float animated_radius = rect(agent.action_time, t0, t1)  * animated_radius1 +
                            rect(agent.action_time, t1, t2)  * animated_radius2 +
                            step(t2, agent.action_time)  * animated_radius3
                            ;


    vec4 gun_colors = vec4(3.7, 3.7, 3.7, 1.0);
    ShapeVertexAttributes tower_va;
    tower_va.pos = agent.pos + vec2(0., -agent_radius*0.23f);
    tower_va.scale = vec2(animated_radius);
    tower_va.scale2 = vec2(animated_radius*0.96);
    tower_va.corner_radius = tower_va.scale.x/8.f;
    tower_va.angle = 0.f;
    tower_va.outline_color = vec4(gun_colors.rgb*0.1, 1.);
    tower_va.color = vec4(gun_colors.rgb*0.1, 1.);
    tower_va.outline_width = animated_radius * 0.35f;
    tower_va.smooth_factor = animated_radius * 0.05f;
    tower_va.depth = 1u;//uint(round((agent.pos.y/(CONFIG_TILE_DIM*256.) * 100000.f)));
    tower_va.shape_type = RECT_SHAPE_TYPE;
    uint new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;
    tower_va.pos = agent.pos + vec2(0., 0.);

    tower_va.pos = agent.pos;
    tower_va.scale = vec2(animated_radius);
    tower_va.corner_radius = tower_va.scale.x/4.f;
    tower_va.angle = 0.;
    tower_va.outline_color = gun_colors;
    tower_va.color = vec4(vec3(0.), 1.);//gun_colors;
    tower_va.outline_width = animated_radius * 0.35f;
    tower_va.smooth_factor = animated_radius * 0.15f; 
    tower_va.depth = uint(round((agent.pos.y + agent.pos.x)/(CONFIG_TILE_DIM*256.) * 100000.f)) + 1u;
    new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;
}
#endif //DRAW


#endif // TOWER_WALL_H