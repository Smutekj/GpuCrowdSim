#ifndef TOWER_CHAIN_H
#define TOWER_CHAIN_H

void updateChainTower(inout Tower tower, inout Agent agent, in uint agent_id, uint target_agent_index, float dt)
{
    bool is_building = isStatusSet(tower, TOWER_STATUS_BUILDING);
    bool is_fighting = !is_building && getMotionState(agent.status) == AGENT_STATE_FIGHTING;
    float attack_speed = getAttackSpeed(agent);

    if(is_fighting)
    {
        if(agent.action_time < dt / 2. && target_agent_index != NULL_AGENT_ID)
        {
            const float chain_period = 1.;
            const uint max_chain_links = 5u;
            ChainLink link;
            link.pos = agents[target_agent_index].pos;
            link.prev_pos = agent.pos;
            setLifetime(link, chain_period * float(max_chain_links));
            setAge(link, 0.);
            link.agent_id = encodeId(target_agent_index, getGeneration(agents[target_agent_index]));
            link.prev_agent_id = agent_id;
            link.applier_agent_id = agent_id;
            link.value1 = getDamage(agent);
            link.value2 = 0u;
            link.link_rank_max_rank = 0u;
            setRank(link, 0u);
            setMaxRank(link, max_chain_links - 1u);
            link.status_type_team_id = 0u;
            setTeamId(link, getTeamId(agent));
            setType(link, CHAIN_TOWER_CHAIN_TYPE);
            link.chain_period = chain_period;
            link.hop_range = 3. * CONFIG_TILE_DIM;
            link.chain_id = floatBitsToUint(u_time) ^ agent_id;
            if(link.chain_id == 0u)
            {
                link.chain_id = 1u;
            }
            setStatus(link, IS_LAST_LINK_CHAIN_STATUS_BIT);

            uint new_link_slot = atomicAdd(chain_links_alive_out_count, 1u);
            chain_links_alive_out[new_link_slot] = link;

            Event e;
            e.pos = agent.pos;
            e.type = LIGHTNING_SHOT_EVENT_TYPE;
            pushEvent(e);
        }

        agent.action_time += dt;
        tower.action_time += dt;
        if(agent.action_time >= 1. / attack_speed)
        {
            agent.status = setMotionState(agent.status, AGENT_STATE_TURNING);
            agent.action_time = 0.;
            tower.action_time = 0.;
        }
    }
}

#endif // TOWER_CHAIN_H
