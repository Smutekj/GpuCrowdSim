#version 460

precision highp float;

#include "commonBindings.h"
layout(local_size_x = AGENTS_LOCAL_SIZE_X, local_size_y = 1, local_size_z = 1)in;

#include "bufferMacros.glsl"
#include "commonCombat.h"
#include "agent.glsl"
#include "searchGrid.glsl"

MAKE_ARRAY_BUFFER(agent, Agent, AGENTS_ARRAY_BUFFER_BINDING, readonly);
MAKE_ALIVE_IDS_IN_BUFFER(agent, Agent, ALIVE_IN_BUFFER_BINDING, readonly);
MAKE_SEARCH_GRID_VALUES(NEW_PROJECTILES_BUFFER_BINDING, readonly);
MAKE_SEARCH_GRID_RESULTS(PROJECTILES_ARRAY_BUFFER_BINDING,writeonly);


#include "combatGridHelpers.glsl"



#line 46 0
void main() {

    uint invocation_id = gl_GlobalInvocationID.x;
    if(invocation_id >= agents_alive_in_count)
    {
        return;
    }
    
    uint agent_id = agents_alive_in[invocation_id];
    uint agent_index = decodeId(agent_id).id;
    Agent agent = agents[agent_index];

    uint grid_id = combatGridId(agent.pos);
    uint pf_grid_id = pathfindingGridPosAt(agent.pos);
    
    uint agent_health = encodeDamage(agent.max_health);
    uint agent_speed = getSpeedUint(agent.max_health);
    uint armor_type = agent_bases[getType(agent)].armor_type;
    
    SearchCriteria best_values =  search_cell_values[grid_id][armor_type];
    
    if(best_values.min_health = agent_health)
    {
        best_agent_cells[grid_id].min_health = agent_id;
    }
    if(best_values.max_health = agent_health)
    {
        best_agent_cells[grid_id].max_health = agent_id;
    }
}
