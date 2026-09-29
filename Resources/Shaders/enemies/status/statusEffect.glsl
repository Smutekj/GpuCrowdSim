#ifndef STATUS_EFFECT_H
#define STATUS_EFFECT_H

#include "entityId.glsl"
#include "entity.glsl"
#include "commonBindings.h"
#include "commonCombat.h"
#include "enemy.glsl"

struct StatusEffect{
    float duration;
    float total_duration;   

    uint entity_id;         //! who the effect is applied to 
    uint applier_entity_id; //! who applied the effect
    
    uint type;              //! what the effect is

    float value1;           //! contains necessary values to apply the effect 
    float value2;           //! contains necessary values to apply the effect 

    uint next_list_item;
};

layout(std430, binding = STATUS_EFFECTS_ALIVE_IN_BUFFER_BINDING) buffer NewStatusEffects
{
    uint new_status_effects_count;
    uint new_status_effects_paddding1;
    uint new_status_effects_paddding2;
    uint new_status_effects_paddding3;
    StatusEffect new_status_effects[];
};
layout(std430, binding = STATUS_EFFECTS_ALIVE_IN_BUFFER_BINDING) buffer StatusEffectAliveIn
{
    uint status_effects_alive_in_count;
    uint status_effects_alive_in[];
};
layout(std430, binding = STATUS_EFFECTS_ALIVE_OUT_BUFFER_BINDING) buffer StatusEffectAliveOut
{
    uint status_effects_alive_out_count;
    uint status_effects_alive_out[];
};
layout(std430, binding = STATUS_EFFECTS_ARRAY_BUFFER_BINDING) buffer StatusEffectArray
{
    uint status_effects_freelist_head;
    uint status_effects_count;
    uint status_effects_max_count;
    uint statsu_effects_array_padding;
    StatusEffect status_effects[];
};


uint popStatusEffectFreelist()
{
    uint old_head = atomicAdd(status_effects_freelist_head, 0);
    while (old_head != 0)
    {
        uint next_head = status_effects[old_head].next_list_item;
        uint prev = atomicCompSwap(status_effects_freelist_head, old_head, next_head);
        if (prev == old_head)
        {
            return old_head;
        }
        old_head = prev;
    }
    return 0;
}
void pushStatusEffectFreelist(uint id)
{
    while (true)
    {
        uint old_head = atomicAdd(status_effects_freelist_head, 0);
        status_effects[id].next_list_item = old_head;
        uint prev = atomicCompSwap(status_effects_freelist_head, old_head, id);
        if (prev == old_head)
        {
            return;
        }
        old_head = prev;
    }
}
uint insertStatusEffect(StatusEffect new_value)
{
    uint new_id = popStatusEffectFreelist();
    if (new_id == 0)
    {
        new_id = atomicAdd(status_effects_max_count, 1) + 1;
    }
    status_effects[new_id] = new_value;

    atomicAdd(status_effects_count, 1);
    uint new_count = atomicAdd(status_effects_alive_out_count, 1);
    status_effects_alive_out[new_count] = new_id;

    return new_id;
}


void pushStatusEffectToList(uint status_effect_id)
{
    StatusEffect effect = status_effects[status_effect_id];
    uint index = decodeId(effect.entity_id).id;

    //! add the status effects id to the status_effect_list of the applied entity
    //! maybe add some upper limit on tries? (but it should almost always be 1-2 at max...) 
    while (true)
    {
        uint old_head = atomicAdd(agents[index].status_effects_list_head, 0);
        uint prev = atomicCompSwap(agents[index].status_effects_list_head, old_head, status_effect_id);
        if (prev == old_head)
        {
            status_effects[status_effect_id].next_list_item = old_head;
            return ;
        }
        old_head = prev;
    }
}

//! checks if the applier_id is already in the status_effect_list
//! if it is, only reapplies the effect
//! otherwise is added among new effects and to the list
uint applyNewStatusEffect(StatusEffect new_effect, uint applier_id, uint entity_id)
{
    uint index = decodeId(entity_id).id;
    uint curr = agents[index].status_effects_list_head;
    
    while(curr != NULL_EFFECT_ID)
    {
        StatusEffect curr_effect = status_effects[curr];
        if( curr_effect.type == new_effect.type &&
            curr_effect.applier_entity_id == applier_id)
        {
            //! effect by this applier already exists
            //! only reapply the duration
            status_effects[curr].duration = 0.;
            return NULL_EFFECT_ID;
        }
        
        curr = curr_effect.next_list_item;        
    }


    new_effect.duration = 0.;
    new_effect.applier_entity_id = applier_id;
    new_effect.entity_id = entity_id;
    uint new_effect_id = insertStatusEffect(new_effect);
    //! add the status effects id to the status_effect_list of the applied entity
    //! maybe add some upper limit on tries? (but it should almost always be 1-2 at max...) 
    while (true)
    {
        uint old_head = atomicAdd(agents[index].status_effects_list_head, 0);
        status_effects[new_effect_id].next_list_item = old_head;
        uint prev = atomicCompSwap(agents[index].status_effects_list_head, old_head, new_effect_id);
        if (prev == old_head)
        {
            return new_effect_id;
        }
        old_head = prev;
    }
    return NULL_EFFECT_ID;
}


#endif //STATUS_EFFECT