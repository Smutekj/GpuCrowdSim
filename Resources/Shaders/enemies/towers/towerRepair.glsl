#ifndef TOWER_REPAIR_H
#define TOWER_REPAIR_H

#line 5 __FILE__ 

#ifdef UPDATE 
void spawnParticlesOnHealing(Agent agent)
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

void updateRepairTower(inout Tower tower, inout Agent agent, uint agent_id, uint target_agent_index, float dt)
{
    agent.status = setMotionState(agent.status, AGENT_STATE_CHASING);
    if(target_agent_index != NULL_AGENT_ID)
    {
        float max_health = agents[target_agent_index].max_health;
        if(agents[target_agent_index].health >= max_health)
        {
            //! there is no need to heal -> reset target 
            agents[target_agent_index].health = max_health;
            agent.target_id = NULL_AGENT_ID; //! reset the target if we fully healed the unit
        }else{
            //! heal found target 
            atomicAdd(agent_modifiers[target_agent_index].health_healed, encodeDamage(getDamage(agent) * u_dt)); 
            agent.status = setMotionState(agent.status, AGENT_STATE_FIGHTING);
        }
    }
}
#endif //UPDATE

#ifdef DRAW

void drawRepairTower(in Tower tower, in Agent agent)
{
    vec2 radius_angle = getRadiusAngle(agent);
    float agent_radius = radius_angle.x;
    float agent_angle = radius_angle.y;
    vec2 agent_orient = vec2(cos(agent_angle), sin(agent_angle));
    
    float attack_speed = getAttackSpeed(agent);
    float anim_period = 1.0/attack_speed;
    float max_radius = agent_radius * 1.0;
    float min_radius = agent_radius * 0.8;
    float animated_radius = mix(min_radius, max_radius, sin(agent.action_time/anim_period)*0.5 + 0.5);

    vec4 gun_colors = vec4(0.0, 3.5, 0.2, 1.3);
    ShapeVertexAttributes tower_va;
    tower_va.pos = agent.pos + vec2(0., -agent_radius*0.23f);
    tower_va.scale = vec2(animated_radius*1.0);
    tower_va.corner_radius = tower_va.scale.x*0.1f;
    tower_va.angle = agent_angle;
    tower_va.outline_color = vec4(gun_colors.rgb*0.3, 1.);
    tower_va.color = vec4(gun_colors.rgb*0.3, 1.);
    tower_va.outline_width = animated_radius * 0.35f;
    tower_va.smooth_factor = animated_radius * 0.15f;
    tower_va.depth = 1u;//uint(round((agent.pos.y/(CONFIG_TILE_DIM*256.) * 100000.f)));
    tower_va.shape_type = RECT_SHAPE_TYPE;
    // uint new_slot = atomicAdd(shapes_alive_in_count, 1u);
    // shapes_alive_in[new_slot] = tower_va;

    tower_va.pos = agent.pos;
    tower_va.scale = vec2(animated_radius);
    tower_va.scale2 = animated_radius * vec2(1., 0.4);
    tower_va.corner_radius = tower_va.scale.x*0.1f;
    tower_va.angle = agent_angle;
    tower_va.outline_color = gun_colors;
    tower_va.color = vec4(gun_colors.rgb*0.1f, 1.f);
    tower_va.outline_width = animated_radius * 0.15f;
    tower_va.smooth_factor = animated_radius * 0.05f; 
    tower_va.shape_type = CROSS_SHAPE_TYPE;
    tower_va.depth = uint(round((agent.pos.y + agent.pos.x)/(CONFIG_TILE_DIM*256.) * 100000.f)) + 1u;
    uint new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;
    
    tower_va.pos = agent.pos + vec2(0., -0.23 * agent_radius);
    tower_va.color = vec4(gun_colors.rgb*0.1f, 1.f);
    tower_va.outline_color = tower_va.color;
    tower_va.depth = 1u;
    new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;
    
    bool is_fighting = getMotionState(agent.status) == AGENT_STATE_FIGHTING;
    if(agent.target_id != NULL_AGENT_ID && is_fighting)
    {
        //! tower is healing so draw healing beam
        BeamVertexAttribute beam;
        beam.color = vec4(0.,10.,1.,0.8);;
        beam.outline_color = vec4(0.,20.,3.,0.8);
        beam.start_pos = agent.pos;
        beam.end_pos = agents[decodeId(agent.target_id).id].pos;
        beam.width = CONFIG_TILE_DIM;
        beam.outline_width = CONFIG_TILE_DIM/4.f;
        beam.time = 0.;
        
        uint beam_slot = atomicAdd(beams_alive_in_count, 1u);
        beams_alive_in[beam_slot] = beam;
    }
}
#endif //DRAW


#endif // TOWER_REPAIR_H