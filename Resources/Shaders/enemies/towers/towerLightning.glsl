#ifndef TOWER_LIGHTNING_H
#define TOWER_LIGHTNING_H


#ifdef UPDATE_ANIM

#include "lygia/animation/easing.glsl"
#include "animUtils.glsl"

#line 11 10 

float lightningRecoil(float t,  float time_scale, float amplitude)
{
    const float KICK_TIME = 0.25;
    const float DAMPING   = 2.0;
    const float SPRING    = 8.0;

    // Convert real time to animation time
    t /= max(time_scale, 0.0001);

    // Phase 1: fast ease-out kick (0 -> 1)
    float k = clamp(t / KICK_TIME, 0.0, 1.0);
    float kick = 1.0 - pow(1.0 - k, 3.0);

    // Phase 2: damped spring return (1 -> 0, small overshoot)
    float r = max(t - KICK_TIME, 0.0);
    float ret = exp(-DAMPING * r) * cos(SPRING * r);

    return amplitude * (t < KICK_TIME ? kick : ret);
}


TowerPose getLightningTargetPose(uint state, float state_time, float action_time, float anim_period)
{
    TowerPose p;
    
    if(state == ANIM_STATE_FIGHTING)
    {
        float scale_alpha = peak(action_time, 0., anim_period*0.05, 0.5*anim_period, 1.);
        p.offset = mix(0., -0.3, scale_alpha);//cannonRecoil(action_time, anim_period, -0.3f);
        p.scale  = mix(0.9, 1.0, scale_alpha);
    }
    else if(state == ANIM_STATE_BUILDING)
    {
        float t = clamp(state_time / BUILDING_BUILD_TIME, 0., 1.);
        p.offset = 0.;
        p.scale  = 0.9 * buildingAnim(t, 1.);   
    }
    else // IDLE
    {
        p.offset = 0.;
        p.scale  = 0.9;
    }
    return p;
}
void updateLightningTowerAnim(inout Tower tower, uint requested_anim_state, float anim_period, float dt)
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

    TowerPose target = getLightningTargetPose(tower.anim_state, tower.anim_state_time,
                                     tower.action_time, anim_period);

    float t = clamp(tower.anim_blend_time / ANIM_BLEND_DURATION, 0., 1.);
    t = t*t*(3. - 2.*t); // smoothstep

    tower.anim_offset = mix(tower.anim_offset_at_change, target.offset, t);
    tower.anim_scale  = mix(tower.anim_scale_at_change, target.scale,  t);
}

#endif //UPDATE_ANIM
#ifdef UPDATE 

void spawnParticlesOnShootingLightning(Agent agent)
{
    vec2 radius_angle = getRadiusAngle(agent);
    float agent_radius = radius_angle.x;
    float angle = radius_angle.y;
    vec2 agent_orient = vec2(cos(angle), sin(angle));

    ParticleSpawner spawner;
    setV1(spawner, 0.25);
    setV2(spawner, 0.0);
    spawner.pos = agent.pos + agent_orient * agent_radius;
    spawner.lifetime = 0.02;
    spawner.particle_lifetime = 0.5;
    spawner.particle_lifetime_spread = 0.0;
    spawner.color1 = vec4(0,1.2,0.5,1);
    spawner.color2 = vec4(0,0,1,1);
    spawner.scale = vec2(agent_radius/6.f);
    spawner.size_spread = 0.0;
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

void updateLightningTower(inout Tower tower, inout Agent agent, in uint agent_id, uint target_agent_index, float dt)
{
    bool is_building = isStatusSet(tower, TOWER_STATUS_BUILDING);
    bool is_fighting = !is_building && getMotionState(agent.status) == AGENT_STATE_FIGHTING;
    
    // bool is_focused = units[tower.cpu_id].fo

    uint agent_index = decodeId(agent_id).id;
    float attack_speed = getAttackSpeed(agent);
    float attack_cooldown =  1./attack_speed;
    
    agent.action_time += dt;
    if(is_fighting)
    {
        tower.action_time += dt;
        if(tower.action_time > dt && agent.action_time > attack_cooldown)
        {
            agent.action_time = 0.f;
            tower.action_time = 0.f;
            setMotionState(agent.status, AGENT_STATE_TURNING);

            //! shoot lightning chain
            SearchQuery query;
            query.center_pos = agents[target_agent_index].pos;
            query.focus_pos = query.center_pos;
            query.max_radius = getRange(agent);
            query.focus_radius = getRange(agent);
            query.team_id = 1u - getTeamId(agent);
            query.count = 1;
            query.exception_agent_index = NULL_AGENT_ID;
            query.see_through_walls = true;

            uint found_agent_indices[MAX_SEARCH_COUNT];
            uint found_count = findFirstNAgentsInFocus(query, found_agent_indices);

            vec2 prev_pos      = agent.pos;
            uint prev_agent_id = agent_id;
            for(uint i = 0; i < found_count; ++i)
            {
                uint found_agent_index = found_agent_indices[i];
                vec2 pos = agents[found_agent_index].pos;

                ChainLink link; 
                link.pos = pos;
                link.prev_pos = prev_pos;
                setLifetime(link, 0.5);
                setAge(link, 0.);
                link.agent_id =  encodeId(found_agent_index, getGeneration(agents[found_agent_index]));
                link.prev_agent_id = prev_agent_id;
                link.applier_agent_id = agent_id;
                link.value1 = getDamage(agent);
                link.link_rank_max_rank_fork_count = 0u;
                setRank(link, 0);
                setMaxRank(link, 4);
                setForkCount(link, 2);
                setForkTime(link, 0.2);
                link.status_type_team_id = 0u;
                setTeamId(link, getTeamId(agent));
                if(i + 1 == found_count) 
                {
                    //! last link
                    setStatus(link, IS_LAST_LINK_CHAIN_STATUS_BIT);
                    setRank(link, 0);
                }
                uint new_link_slot = atomicAdd(chain_links_alive_out_count, 1u);
                chain_links_alive_out[new_link_slot] = link;

                prev_pos      = pos;
                prev_agent_id = link.agent_id;
            }
            
            Event e;
            e.pos = agent.pos;
            e.type = LIGHTNING_SHOT_EVENT_TYPE;
            pushEvent(e);
        }
    }
}
#endif //UPDATE

#ifdef DRAW

#line 79 __FILE__

void drawLightningTower(in Tower tower, in uint agent_status, in vec2 agent_pos, in float agent_radius, in float agent_angle)
{
    vec2 agent_orient = vec2(cos(agent_angle), sin(agent_angle));

    float recoil = agent_radius * tower.anim_offset;
    float color_factor = (tower.anim_scale - 0.9)*5.;
    float animated_radius = agent_radius * tower.anim_scale;
    vec4 gun_colors = vec4(1.1, 1.1, 1.1, 1.0);

    //! shadow
    ShapeVertexAttributes tower_va;
    tower_va.pos = agent_pos + vec2(0., -agent_radius*0.23f);
    tower_va.pos += recoil * agent_orient;
    tower_va.scale = vec2(animated_radius);
    tower_va.scale2 = vec2(animated_radius*0.7f, animated_radius*0.9);
    tower_va.corner_radius = tower_va.scale.x/2.f;;
    tower_va.angle = agent_angle;
    tower_va.outline_color = vec4(gun_colors.rgb*0.03, 1.);
    tower_va.color = vec4(gun_colors.rgb*0.03, 1.);
    tower_va.outline_width = animated_radius * 0.35f;
    tower_va.smooth_factor = animated_radius * 0.15f;
    tower_va.depth = getDepth(agent_pos, u_depth_scale) + 2u;
    tower_va.shape_type = RECT_SHAPE_TYPE;
    uint new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;

    //! tower itself
    tower_va.pos = agent_pos;
    tower_va.pos += recoil * agent_orient;
    tower_va.outline_color = vec4(gun_colors.rgb + color_factor*vec3(0,0.5,5.), 1.);
    tower_va.outline_width = animated_radius * (0.35f + 0.3 *  color_factor);
    tower_va.smooth_factor = animated_radius * (0.15f + 0.4 * color_factor);
    tower_va.color = vec4(gun_colors.rgb*0.03, 1.0);
    tower_va.depth = getDepth(agent_pos, u_depth_scale);
    new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = tower_va;
    //! gun 
    ShapeVertexAttributes gun_va = tower_va;
    gun_va.depth += 1u;
    gun_va.pos = agent_pos + agent_orient * tower_va.scale.x*0.4f + agent_orient * recoil;
    gun_va.scale = vec2(agent_radius);
    gun_va.scale2 = vec2(agent_radius*0.8f, agent_radius * 0.4f);
    gun_va.outline_width = agent_radius*0.2f;
    gun_va.corner_radius = agent_radius*0.1f;
    new_slot = atomicAdd(shapes_alive_in_count, 1u);
    shapes_alive_in[new_slot] = gun_va;
}
#endif //DRAW


#endif // TOWER_LIGHTNING_H