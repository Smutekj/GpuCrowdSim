#ifndef COMBAT_GRID_HELPERS_H
#define COMBAT_GRID_HELPERS_H

#include "combatGrid.glsl"
#include "map/rayCast.glsl"
#line 7 8

void pushToCombatCellList(uint entity_id, uint cell_id, uint team_id)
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
    
    uint grid_cell_id = combatGridId(pos);
    pushToCombatCellList(entity_id, grid_cell_id, team_id);
}

uint findFirstEnemy(uint entity_id, uint team_id, float max_distance, bool see_through_walls)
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
    int max_delta_ind = int(ceil(max_distance/combat_grid_dim));
    for(int diy = -max_delta_ind; diy <= max_delta_ind; ++diy) 
    {
        for(int dix = -max_delta_ind; dix <= max_delta_ind; ++dix) 
        {
            ivec2 neighbour_cell_coord = ivec2(grid_cell_coord.x + dix, grid_cell_coord.y + diy);                      
            uint neighbour_cell_id = combatGridCoordToId(neighbour_cell_coord);
            
            if(!isInCombatGrid(neighbour_cell_coord))
            {
                continue;
            }
            
            uint curr = combat_grid[neighbour_cell_id].heads[team_id];
            while(curr != NULL_AGENT_ID)
            {
                float dist = distance(pos, agents[curr].pos);
                bool visible = see_through_walls || lineOfSight(pos, agents[curr].pos).hit_tile_id == TILE_TYPE_NONE;
                if(dist < min_dist && visible)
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

uint findLowestHealthAgentInFocus(uint entity_id, uint team_id, vec2 focus_center, float focus_radius, float max_distance)
{
    vec2 pos = agents[entity_id].pos;
    if(!isInCombatGrid(focus_center))
    {
        return NULL_AGENT_ID;
    }

    uint best_agent = NULL_AGENT_ID;
    ivec2 grid_cell_coord = combatGridCoord(focus_center);

    //! find closest agent on the combat grid
    float min_health = 10000000.f;
    int max_delta_ind = int(ceil((focus_radius)/combat_grid_dim));
    for(int diy = -max_delta_ind; diy <= max_delta_ind; ++diy) 
    {
        for(int dix = -max_delta_ind; dix <= max_delta_ind; ++dix) 
        {
            ivec2 neighbour_cell_coord = ivec2(grid_cell_coord.x + dix, grid_cell_coord.y + diy);                      
            uint neighbour_cell_id = combatGridCoordToId(neighbour_cell_coord);
            
            if(!isInCombatGrid(neighbour_cell_coord))
            {
                continue;
            }
            
            uint curr = combat_grid[neighbour_cell_id].heads[team_id];
            while(curr != NULL_AGENT_ID)
            {
                if(curr == entity_id)
                {
                    curr = agents[curr].next_list_item;
                    continue;
                }
                float focus_dist2 = dot(focus_center - agents[curr].pos, focus_center - agents[curr].pos);
                float agent_dist2 = dot(pos- agents[curr].pos, pos - agents[curr].pos);
                float health = agents[curr].health;
                float max_health = agents[curr].max_health;
                float health_fraction = health / max_health;
                if( focus_dist2 < focus_radius * focus_radius && 
                    agent_dist2 < max_distance * max_distance &&
                    health_fraction < min_health)
                {
                    min_health = health_fraction;
                    best_agent = curr;
                }
                curr = agents[curr].next_list_item;
            }
        }
    }
    return best_agent;
}

uint findFirstAgentInCell( ivec2 neighbour_cell_coord, uint exception_agent_index, uint team_id,
        vec2 center_pos, vec2 focus_center, float focus_radius, float max_distance,
                        bool see_through_walls)
{
    if(!isInCombatGrid(neighbour_cell_coord))
    {
        return NULL_AGENT_ID;
    }
    
    uint neighbour_cell_id = combatGridCoordToId(neighbour_cell_coord);
    
    uint curr = combat_grid[neighbour_cell_id].heads[team_id];
    while(curr != NULL_AGENT_ID)
    {
        if(curr == exception_agent_index)
        {
            curr = agents[curr].next_list_item;
            continue;
        }
        bool visible = see_through_walls || lineOfSight(center_pos, agents[curr].pos).hit_tile_id == TILE_TYPE_NONE;

        float focus_dist2 = dot(focus_center - agents[curr].pos, focus_center - agents[curr].pos);
        float agent_dist2 = dot(center_pos - agents[curr].pos, center_pos - agents[curr].pos);
        if( focus_dist2 < focus_radius * focus_radius && 
            agent_dist2 < max_distance * max_distance &&
            visible
            )
        {
            return curr;
        }
        curr = agents[curr].next_list_item;
    }
    return NULL_AGENT_ID;
}

uint findFirstAgentInFocus(uint entity_id, uint team_id, vec2 focus_center, float focus_radius, float max_distance, bool see_through_walls)
{
    vec2 center_pos = agents[entity_id].pos;
    if(!isInCombatGrid(focus_center))
    {
        return NULL_AGENT_ID;
    }

    uint best_agent_index = NULL_AGENT_ID;
    ivec2 grid_cell_coord = combatGridCoord(focus_center);
    int max_delta_ind = int(ceil((focus_radius)/combat_grid_dim));

    // ivec2 di;
    /* for(int level = 0; level <= max_delta_ind; ++level)
    {
        di.y = level;
        for(di.x = -level; di.x < level; ++di.x) 
        {
            ivec2 neighbour_cell_coord = ivec2(grid_cell_coord.x + di.x, grid_cell_coord.y + di.y);                      
            uint best_agent_index = findFirstAgentInCell(neighbour_cell_coord, entity_id, team_id, focus_center, focus_radius, max_distance, see_through_walls);
            if(best_agent_index != NULL_AGENT_ID)
            {
                return best_agent_index;
            }
        }
        di.x = level;
        for(di.y = level; di.y > -level; --di.y) 
        {
            ivec2 neighbour_cell_coord = ivec2(grid_cell_coord.x + di.x, grid_cell_coord.y + di.y);                      
            uint best_agent_index = findFirstAgentInCell(neighbour_cell_coord, entity_id, team_id, focus_center, focus_radius, max_distance, see_through_walls);
            if(best_agent_index != NULL_AGENT_ID)
            {
                return best_agent_index;
            }

        }
        di.y = -level;
        for(di.x = level; di.x > -level; --di.x) 
        {
            ivec2 neighbour_cell_coord = ivec2(grid_cell_coord.x + di.x, grid_cell_coord.y + di.y);                      
            uint best_agent_index = findFirstAgentInCell(neighbour_cell_coord, entity_id, team_id, focus_center, focus_radius, max_distance, see_through_walls);
            if(best_agent_index != NULL_AGENT_ID)
            {
                return best_agent_index;
            }
        }
        di.x = -level;
        for(di.y = -level; di.y < level; ++di.y) 
        {
            ivec2 neighbour_cell_coord = ivec2(grid_cell_coord.x + di.x, grid_cell_coord.y + di.y);                      
            uint best_agent_index = findFirstAgentInCell(neighbour_cell_coord, entity_id, team_id, focus_center, focus_radius, max_distance, see_through_walls);
            if(best_agent_index != NULL_AGENT_ID)
            {
                return best_agent_index;
            }
        }
    } */

    // search from focus center in layers 
    for (int level = 0; level <= max_delta_ind; ++level)
    {
        for (int dy = -level; dy <= level; ++dy)
        {
            // Top/bottom rows: visit every cell. Middle rows: only the two edge cells.
            int step_i = (abs(dy) == level) ? 1 : max(2 * level, 1);

            for (int dx = -level; dx <= level; dx += step_i)
            {
                ivec2 neighbour_cell_coord = ivec2(grid_cell_coord.x + dx, grid_cell_coord.y + dy);                      

                best_agent_index = findFirstAgentInCell(
                    neighbour_cell_coord, entity_id, team_id,
                    center_pos, focus_center,  focus_radius, max_distance, see_through_walls);

                if (best_agent_index != NULL_AGENT_ID)
                {
                    return best_agent_index;
                }
            }
        }
    }
    return best_agent_index;
}

// uint findFirstAgentInFocus2(uint entity_id, uint team_id, vec2 focus_center, float focus_radius, float max_distance)
// {
//     vec2 pos = agents[entity_id].pos;
//     if(!isInCombatGrid(focus_center))
//     {
//         return NULL_AGENT_ID;
//     }

//     uint best_agent = NULL_AGENT_ID;
//     ivec2 grid_cell_coord = combatGridCoord(focus_center);

//     //! find closest agent on the combat grid
//     int max_delta_ind = int(ceil((focus_radius)/combat_grid_dim));
//     for(uint layer = 0; layer < max_delta_ind; ++layer)
//         {
//             for(int diy = ; diy <= max_delta_ind; ++diy) 
//             {
            
//         }
//         }
//     for(int diy = -max_delta_ind; diy <= max_delta_ind; ++diy) 
//     {
//         for(int dix = -max_delta_ind; dix <= max_delta_ind; ++dix) 
//         {
//             ivec2 neighbour_cell_coord = ivec2(grid_cell_coord.x + dix, grid_cell_coord.y + diy);                      
//             uint neighbour_cell_id = combatGridCoordToId(neighbour_cell_coord);
            
//             if(!isInCombatGrid(neighbour_cell_coord))
//             {
//                 continue;
//             }
            
//             uint curr = combat_grid[neighbour_cell_id].heads[team_id];
//             while(curr != NULL_AGENT_ID)
//             {
//                 if(curr == entity_id)
//                 {
//                     curr = agents[curr].next_list_item;
//                     continue;
//                 }
//                 float focus_dist2 = dot(focus_center - agents[curr].pos, focus_center - agents[curr].pos);
//                 float agent_dist2 = dot(pos- agents[curr].pos, pos - agents[curr].pos);
//                 if( focus_dist2 < focus_radius * focus_radius && 
//                     agent_dist2 < max_distance * max_distance )
//                 {
//                     best_agent = curr;
//                 }
//                 curr = agents[curr].next_list_item;
//             }
//         }
//     }
//     return best_agent;
// }

#endif //COMBAT_GRID_HELPERS_H