#ifndef TOWER_CHAIN_H
#define TOWER_CHAIN_H

void updateChainTower(inout Tower tower, inout Agent agent, in uint agent_id, uint target_agent_id, float dt)
{
    uint target_agent_index = decodeId(target_agent_id).id;
    uint target_agent_gen = decodeId(target_agent_id).generation;

    bool is_building = isStatusSet(tower, TOWER_STATUS_BUILDING);
    bool is_fighting = !is_building && getMotionState(agent) == AGENT_STATE_FIGHTING;
    bool is_chanelling = isStatusSet(agent, IS_CHANNELLING_BIT_OFFSET);
    float attack_speed = getAttackSpeed(agent);
    
    if(is_chanelling)
    {
        tower.action_time += dt;
    }

    if(is_fighting && !is_chanelling)
    {
        //! we have target  -> we start chanelling
        agent.action_time += dt;
        tower.action_time = 0.;
        if(agent.action_time > 0.1f)
        {
            //! only start chanelling after some activation time 
            // return;
        }
        setStatus(agent, IS_CHANNELLING_BIT_OFFSET); 

        //! create new channelled chain
        const float chain_period = 1.;
        const uint max_chain_links = 100u;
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
        link.link_rank_max_rank_fork_count = 0u;
        setRank(link, 0u);
        setMaxRank(link, max_chain_links - 1u);
        setForkCount(link, 1u);
        setForkTime(link, 0.2f);
        link.status_type_team_id = 0u;
        setTeamId(link, getTeamId(agent));
        setType(link, CHAIN_TOWER_CHAIN_TYPE);
        setStatus(link, IS_CHANNELLED_CHAIN_STATUS_BIT);
        link.chain_period = chain_period;
        link.hop_range = 3. * CONFIG_TILE_DIM;
        setStatus(link, IS_LAST_LINK_CHAIN_STATUS_BIT);

        uint new_link_slot = atomicAdd(chain_links_alive_out_count, 1u);
        chain_links_alive_out[new_link_slot] = link;
    }
    
    if(is_chanelling && target_agent_index != NULL_AGENT_ID)
    {
        agent.action_time += dt;
        tower.action_time += dt;
    }
}

#endif // TOWER_CHAIN_H
