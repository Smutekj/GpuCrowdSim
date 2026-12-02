#ifndef TARGET_H
#define TARGET_H

#include "agent.glsl"
#include "unit/unit.glsl"
#include "combatGridHelpers.glsl"

uint findTarget(inout Agent agent, uint agent_index, uint team_id, uint cpu_id, bool see_through_walls)
{
    Unit unit = units[cpu_id];
    bool is_focused = getBit(unit.status, FOCUSED_UNIT_STATUS_BIT_OFFSET);
    float max_search_radius = getRange(agent);
    float search_radius = is_focused ? unit.focus_radius : max_search_radius;
    vec2 search_center = is_focused ? unit.focus_center : agent.pos;

    bool needs_new_target = false;
    Target target = getTarget(agent.target_id);
    uint target_agent_index = target.entity_id;
    if(target.entity_id == NULL_AGENT_ID || getGeneration(agents[target.entity_id]) != target.generation) 
    {
        needs_new_target = true; 
        target_agent_index = NULL_AGENT_ID;
    }
    else
    {
        //! check if target is still visible
        vec2 cast_target = agents[target.entity_id].pos;

        float vision_range = getRange(agent);
        float target_distance2 = dot(cast_target - agent.pos, cast_target - agent.pos);
        bool target_in_vision_range = target_distance2 < vision_range * vision_range;
        if(target_in_vision_range)
        {
            RayCast cast_result = lineOfSight(agent.pos, cast_target);
            bool target_visible = cast_result.hit_tile_id == TILE_TYPE_NONE;
            needs_new_target = (!target_visible);
        }else{
            needs_new_target = true;
        }
    
        //! check if we are focused and target left focus
        if(is_focused)
        {
            needs_new_target = (distance(agents[target_agent_index].pos, search_center) > search_radius);
        }
    }

    if(!needs_new_target)
    {
        return target_agent_index;
    }
    target_agent_index = NULL_AGENT_ID;

    //! look for new target
    switch(unit.target_mode)
    {
        case CLOSEST_TARGET_SEARCH_MODE: 
        {
            target_agent_index =
                findFirstAgentInFocus(agent_index, team_id, search_center, search_radius, max_search_radius, see_through_walls);
            if(is_focused && target_agent_index == NULL_AGENT_ID)
            {
                target_agent_index =
                    findFirstAgentInFocus(agent_index, team_id, agent.pos, max_search_radius, max_search_radius, see_through_walls);
            }
            break;
        }
        case FURTHEST_TARGET_SEARCH_MODE:
        {
            target_agent_index = findFirstAgentInFocus(agent_index, team_id, search_center,  search_radius, max_search_radius, see_through_walls);
            break;
        }
        case MOST_HP_TARGET_SEARCH_MODE:
        {
            target_agent_index = findFirstAgentInFocus(agent_index, team_id, search_center,  search_radius, max_search_radius, see_through_walls);
            break;
        }
        case LEAST_HP_TARGET_SEARCH_MODE:
        {
            target_agent_index = findLowestHealthAgentInFocus(agent_index, team_id, search_center, search_radius, max_search_radius);
            break;
        }
    }

    return target_agent_index;
}


#endif