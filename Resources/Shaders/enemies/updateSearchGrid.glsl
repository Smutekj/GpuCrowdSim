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
MAKE_SEARCH_GRID_VALUES(NEW_PROJECTILES_BUFFER_BINDING, );

#include "combatGridHelpers.glsl"


struct SearchCriteria
{
    uint max_speed;
    uint min_health;
    uint max_health;
    uint min_progress; //! progress means g-value of the flowfield
    uint max_progress; //! progress means g-value of the flowfield
};

struct SearchGridCell
{
    SearchCriteria types_criteria[3]; 
};

#define MAKE_SEARCH_GRID_VALUES(binding_slot, specifiers)\
layout (std430, binding = binding_slot) specifiers buffer SearchGridValues \
{ \
    SearchGridCell search_cell_values[]; \
}; 

#define MAKE_SEARCH_GRID_RESULTS(binding_slot, specifiers)\
layout (std430, binding = binding_slot) specifiers buffer SearchGridResults \
{ \
    SearchGridCell best_agent_cells[]; \
};



//! simulation parameters
uniform float u_dt = 0.016;
uniform float u_vision_range = 0.625;

#line 24 0
void main() {

    uint invocation_id = gl_GlobalInvocationID.x;
    if(invocation_id >= agents_alive_in_count)
    {
        return;
    }
    
    uint agent_index = decodeId(agents_alive_in[invocation_id]).id;
    Agent agent = agents[agent_index];

    uint grid_id = combatGridId(agent.pos);
    uint pf_grid_id = pathfindingGridPosAt(agent.pos);
    
    uint agent_health = encodeDamage(agent.max_health);
    uint agent_speed = getSpeedUint(agent.max_health);
    uint armor_type = agent_bases[getType(agent)].armor_type;
    atomicMax(search_cell_values[grid_id][armor_type].max_health, agent_health);
    atomicMin(search_cell_values[grid_id][armor_type].min_health, agent_health);
}
