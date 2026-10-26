#ifndef STATUS_EFFECT_H
#define STATUS_EFFECT_H

#include "entityId.glsl"
#include "commonCombat.h"

struct StatusEffect{
    float duration;
    float total_duration;  

    uint entity_id;         //! who the effect is applied to 
    uint applier_entity_id; //! who applied the effect
    
    uint type;              //! what the effect is

    float value1;           //! contains necessary values to apply the effect 
    float value2;           //! contains necessary values to apply the effect 

    uint next_list_item;    //! next status effect
};

#endif //STATUS_EFFECT