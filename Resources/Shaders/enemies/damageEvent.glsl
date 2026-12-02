#ifndef DAMAGE_EVENT_H
#define DAMAGE_EVENT_H

#include "damageType.h"

struct DamageEvent
{
    float damage;
    uint damage_type;
    uint applier_agent_id;
    uint receiver_agent_id;
};

#define MAKE_DAMAGE_EVENTS_BUFFER(binding_point)                          \
layout(std430, binding = binding_point) buffer DamageEvents                 \
{                                                                                       \
    uint damage_events_count;                                                           \
    uint damage_events_padding1;                                                           \
    uint damage_events_padding2;                                                           \
    uint damage_events_padding3;                                                           \
    DamageEvent damage_events[];                                                         \
}; \
void pushDamageEvent(DamageEvent event) \
{ \
    uint new_slot =  atomicAdd(damage_events_count, 1u); \
    if(new_slot < MAX_DAMAGE_EVENTS_COUNT) \
    { \
        damage_events[new_slot] = event; \
    } \
    else \
    { \
        atomicMin(damage_events_count, MAX_DAMAGE_EVENTS_COUNT); \
    } \
} \
void pushDamageEvent(float damage, uint damage_type, uint applier_agent_id, uint receiver_agent_id) \
{ \
    DamageEvent event; \
    event.damage = damage; \
    event.damage_type = damage_type; \
    event.applier_agent_id = applier_agent_id; \
    event.receiver_agent_id = receiver_agent_id; \
    pushDamageEvent(event); \
}

// #define DAMAGE_TYPE_PHYSICAL    0 
// #define DAMAGE_TYPE_ENERGY      1
// #define DAMAGE_TYPE_PURE        2
float applyDamage(float base_damage, uint damage_type, uint armor_type)
{
    const float damage_modifiers_table[3][3] = {
        {1.4, 0.6, 1.},
        {0.6, 1.4, 1.},
        {1.0, 1.0, 1.}
    };
    
    return base_damage * damage_modifiers_table[damage_type][armor_type];

}

#endif // DAMAGE_EVENT_H
