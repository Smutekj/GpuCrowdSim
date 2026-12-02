#ifndef SEARCH_GRID_H
#define SEARCH_GRID_H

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

#endif //SEARCH_GRID_H