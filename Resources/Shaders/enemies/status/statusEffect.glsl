#ifndef STATUS_EFFECT_H
#define STATUS_EFFECT_H

#include "entityId.glsl"
#include "commonCombat.h"
#include "getSetMacros.glsl"

struct StatusEffect{
    float duration;
    float total_duration;  

    uint entity_id;         //! who the effect is applied to 
    uint applier_agent_id; //! who applied the effect
    
    uint type;              //! what the effect is
    uint generation;              //! what the effect is

    //! contains necessary values to apply the effect 
    float value1;           
    float value2;           
    uint value3;
    uint value4;
    uint value5;

    uint next_list_item;    //! next status effect
};

MAKE_GETSET_UINT(StatusEffect, PrevChainStatusId, value3, 0, 32)
MAKE_GETSET_UINT(StatusEffect, ChainDepth, value4, 0, 32)
MAKE_GETSET_UINT(StatusEffect, Generation, generation, 0, 32)
MAKE_GETSET_UINT(StatusEffect, Type, type, 0, 32)

#endif //STATUS_EFFECT