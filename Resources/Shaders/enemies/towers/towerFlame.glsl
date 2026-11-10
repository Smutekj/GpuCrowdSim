#ifndef TOWER_FLAME_H
#define TOWER_FLAME_H

#line 5 __FILE__ 

#ifdef UPDATE 
void spawnParticlesOnShootingFlame(Agent agent)
{
    vec2 radius_angle = getRadiusAngle(agent);
    float agent_radius = radius_angle.x;
    float angle = radius_angle.y;
    vec2 agent_orient = vec2(cos(angle), sin(angle));

    ParticleSpawner spawner;
    spawner.pos = agent.pos + agent_orient * agent_radius * 0.8;
    spawner.lifetime = 0.02;
    spawner.particle_lifetime = 0.5;
    spawner.particle_lifetime_spread = 0.0;
    spawner.color1 = vec4(1,0.3,0.,0.8);
    spawner.color2 = vec4(0,0,1,1);
    spawner.scale = vec2(agent_radius/6.f);
    spawner.spawn_rate = 200;
    spawner.angle_spread = 1.42f;
    spawner.angle = atan(agent_orient.y, agent_orient.x);
    spawner.vel = vec2(0.f);
    spawner.speed = 0.015; 
    spawner.speed_spread = 0.0085;
    spawner.definition_index = 0;
    spawner.timer = 0.;
    spawner.entity_id = NULL_ENTITY_ID;

    uint new_count = atomicAdd(new_particle_spawners_count, 1u);
    new_particle_spawners[new_count] = spawner;
}

float rand(vec2 co){
    return fract(sin(dot(co, vec2(12.9898, 78.233))) * 43758.5453);
}
void updateFlameTower(inout Tower tower, inout Agent agent, uint target_agent_index, float dt)
{
    Unit unit = units[tower.cpu_id];
    bool is_focused = getBit(unit.status, FOCUSED_UNIT_STATUS_BIT_OFFSET);
    bool is_fighting = getMotionState(agent.status) == AGENT_STATE_FIGHTING;
    bool shoots = (target_agent_index != NULL_AGENT_ID);
    
    vec2 radius_angle = getRadiusAngle(agent);
    float agent_radius = radius_angle.x;
    float angle = radius_angle.y;
    vec2 agent_orient = vec2(cos(angle), sin(angle));

    vec2 target_dr = normalize(agents[target_agent_index].pos - agent.pos);
    float projectile_speed = 0.5f;
    
    if(!shoots)
    {
        return;
    }
    tower.action_time += u_dt * float(is_fighting);
    float attack_speed =  getAttackSpeed(agent);
    uint spawned_count = uint(floor((tower.action_time + u_dt) * attack_speed) - floor(tower.action_time * attack_speed)); 
    for(int i = 0; i < spawned_count; ++i)
    {
        float angle_spread = 0.3*(2.f*rand(vec2(u_time, u_time*4.42141f + float(i)*12.123))-1.);

        mat2 rot = {
            {cos(angle_spread), sin(angle_spread)},
            {-sin(angle_spread), cos(angle_spread)},
        };
        Projectile new_projectile;
        new_projectile.pos            = agent.pos + agent_orient * agent_radius * 0.8;
        new_projectile.vel            = rot * target_dr * projectile_speed;
        new_projectile.target_id      = NULL_AGENT_ID;
        new_projectile.status         = 0;
        new_projectile.team_id        = getTeamId(agent);
        new_projectile.damage         = getDamage(agent);
        new_projectile.radius         = 0.0010f;
        new_projectile.hit_points     = 1;
        new_projectile.lifetime       = 1.5*getRange(agent) / projectile_speed;
        setSplitCount(new_projectile, 0u);
        new_projectile.type           = FIRE_PROJECTILE_TYPE;
            
        uint new_proj_id = atomicAdd(new_projectiles_count, 1u);
        new_projectiles[new_proj_id] = new_projectile;
    }
    spawnParticlesOnShootingFlame(agent);
}
#endif //UPDATE

#ifdef DRAW
void drawFlameTower(in Tower tower, in Agent agent)
{
    vec2 radius_angle = getRadiusAngle(agent);
    float agent_radius = radius_angle.x;
    float agent_angle = radius_angle.y;
    vec2 agent_orient = vec2(cos(agent_angle), sin(agent_angle));

    float anim_period = 60. / getAttackSpeed(agent);
    float expansion_time = anim_period * 0.7;
    float contraction_time = anim_period * 0.3;
    float agent_action_time = mod(tower.action_time, anim_period);

    // uint new_slot = atomicAdd(tris_alive_in_count, 1u);
    // tris_alive_in[new_slot] = tri; 
    vec4 gun_color = vec4(8., 3., 0.1, 2.);
    float anim_x = peak(agent_action_time, 0.f, expansion_time, anim_period, 1.);
    float animated_scale = mix(agent_radius*0.9, agent_radius*1., anim_x);
    
    ShapeVertexAttributes tower_va;
    tower_va.pos = agent.pos + vec2(0., -agent_radius*0.0f);
    tower_va.scale = vec2(agent_radius);
    tower_va.scale2 = vec2(agent_radius, animated_scale);
    tower_va.corner_radius = tower_va.scale.x/8.f;
    tower_va.angle = agent_angle;
    tower_va.outline_color = vec4(gun_color.rgb, 1.);
    tower_va.color = vec4(gun_color.rgb*0.1, 1.);
    tower_va.outline_width = agent_radius * 0.15f;
    tower_va.smooth_factor = agent_radius * 0.15f;
    tower_va.depth = 1u;//uint(round((agent.pos.y/(CONFIG_TILE_DIM*256.) * 100000.f)));
    tower_va.shape_type = TRI_SHAPE_TYPE;
    uint new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;
    
}
#endif //DRAW


#endif // TOWER_FLAME_H