#ifndef COMBAT_GRID_HELPERS_H
#define COMBAT_GRID_HELPERS_H

#include "combatGrid.glsl"
#include "enemy.glsl"

void pushToCombatCellList(uint entity_id, int cell_id, uint team_id)
{
    while(true)
    {
        uint old_head = atomicAdd(combat_grid[cell_id].heads[team_id], 0);
        agents[entity_id].next_list_item = old_head;
        uint prev = atomicCompSwap(combat_grid[cell_id].heads[team_id], old_head, entity_id);
        if(prev == old_head)
        {
            atomicAdd(combat_grid[cell_id].counts[team_id], 1u);
            return;
        }
        old_head = prev;
    }
}

void insertToCombatGrid(uint entity_id, uint team_id)
{
    vec2 pos = agents[entity_id].pos;
    if(!isInCombatGrid(pos))
    {
        return;
    }
    
    int grid_cell_id = combatGridId(pos);
    pushToCombatCellList(entity_id, grid_cell_id, team_id);
}

uint findFirstEnemy(uint entity_id, uint team_id, float max_distance)
{
    uint closest_agent = NULL_AGENT_ID;

    vec2 pos = agents[entity_id].pos;
    if(!isInCombatGrid(pos))
    {
        return closest_agent;
    }

    ivec2 grid_cell_coord = combatGridCoord(pos);

    //! find closest agent on the combat grid
    float min_dist = combat_grid_dim*combat_grid_size.x;
    int max_delta_ind = int(ceil((max_distance)/combat_grid_dim));
    for(int diy = -max_delta_ind; diy <= max_delta_ind; ++diy) 
    {
        for(int dix = -max_delta_ind; dix <= max_delta_ind; ++dix) 
        {
            ivec2 neighbour_cell_coord = ivec2(grid_cell_coord.x + dix, grid_cell_coord.y + diy);                      
            int neighbour_cell_id = combatGridCoordToId(neighbour_cell_coord);
            
            if(!isInCombatGrid(neighbour_cell_coord))
            {
                continue;
            }
            
            uint curr = combat_grid[neighbour_cell_id].heads[team_id];
            while(curr != NULL_AGENT_ID)
            {
                float dist = distance(pos, agents[curr].pos);
                if(dist < min_dist)
                {
                    min_dist = dist;
                    closest_agent = curr;
                }
                curr = agents[curr].next_list_item;
            }
        }
    }
    return closest_agent;
}

uint findLowestHealthAgent(uint entity_id, uint team_id, float max_distance)
{
    uint closest_agent = NULL_AGENT_ID;

    vec2 pos = agents[entity_id].pos;
    if(!isInCombatGrid(pos))
    {
        return closest_agent;
    }

    ivec2 grid_cell_coord = combatGridCoord(pos);

    //! find closest agent on the combat grid
    float min_health = 10000000.f;
    int max_delta_ind = int(ceil((max_distance)/combat_grid_dim));
    for(int diy = -max_delta_ind; diy <= max_delta_ind; ++diy) 
    {
        for(int dix = -max_delta_ind; dix <= max_delta_ind; ++dix) 
        {
            ivec2 neighbour_cell_coord = ivec2(grid_cell_coord.x + dix, grid_cell_coord.y + diy);                      
            int neighbour_cell_id = combatGridCoordToId(neighbour_cell_coord);
            
            if(!isInCombatGrid(neighbour_cell_coord))
            {
                continue;
            }
            
            uint curr = combat_grid[neighbour_cell_id].heads[team_id];
            while(curr != NULL_AGENT_ID)
            {
                float dist = distance(pos, agents[curr].pos);
                float health = agents[curr].health;
                if(dist < max_distance && health < min_health)
                {
                    min_health = health;
                    closest_agent = curr;
                }
                curr = agents[curr].next_list_item;
            }
        }
    }
    return closest_agent;
}

#endif //COMBAT_GRID_HELPERS_H