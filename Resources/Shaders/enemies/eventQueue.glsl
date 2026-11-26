#ifndef EVENT_QUEUE_H
#define EVENT_QUEUE_H

#include "commonBindings.h"
#include "commonCombat.h"
#include "agent.glsl"

struct Event
{
    vec2 pos;
    
    uint type;
    uint data;

    uint reason;
    uint killer_cpu_id;
};

layout(std430, binding = EVENT_QUEUE_BUFFER_BINDING) buffer EventQueue
{
    uint event_queue_first;
    uint event_queue_last;
    uint swarm_agents_alive_count;
    uint event_queue_padding2;
    AgentStats stats[AGENT_TYPES_COUNT];
    Event event_queue[];
};

void pushEvent(Event event)
{
    uint old_last = atomicAdd(event_queue_last, 1u);
    if(old_last >= MAX_EVENT_QUEUE_SIZE_GPU)
    {
        atomicAdd(event_queue_last, -1u);
        return;
    }

    event_queue[old_last] = event;
}

#endif //EVENT_QUEUE_H