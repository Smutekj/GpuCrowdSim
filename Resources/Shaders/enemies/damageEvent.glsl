#ifndef DAMAGE_EVENT_H
#define DAMAGE_EVENT_H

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
void pushDamageEvent(float damage, uint applier_agent_id, uint receiver_agent_id) \
{ \
    DamageEvent event; \
    event.damage = damage; \
    event.damage_type = 0u; \
    event.applier_agent_id = applier_agent_id; \
    event.receiver_agent_id = receiver_agent_id; \
    pushDamageEvent(event); \
}

#endif // DAMAGE_EVENT_H