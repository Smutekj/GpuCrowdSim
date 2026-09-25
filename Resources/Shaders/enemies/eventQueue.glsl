#ifndef EVENT_QUEUE_H
#define EVENT_QUEUE_H

#include "commonBindings.h"

struct Event
{
    vec2 pos;
    uint type;
    uint data;
};

layout(std430, binding = EVENT_QUEUE_BUFFER_BINDING) buffer EventQueue
{
    uint event_queue_first;
    uint event_queue_last;
    Event event_queue[];
};

void pushEvent(Event event)
{
    uint old_last = atomicAdd(event_queue_last, 1u);
    event_queue[old_last % MAX_EVENT_QUEUE_SIZE_GPU] = event;

    uint new_last = old_last + 1u;

    if (new_last >= MAX_EVENT_QUEUE_SIZE_GPU) // avoid underflow before queue has even filled once
    {
        uint desired_first = new_last - MAX_EVENT_QUEUE_SIZE_GPU;
        uint curr_first = atomicAdd(event_queue_first, 0u);

        while (curr_first < desired_first)
        {
            uint prev = atomicCompSwap(event_queue_first, curr_first, desired_first);
            if (prev == curr_first)
            {
                break;               
            } 
            curr_first = prev;
        }
    }
}

#endif //EVENT_QUEUE_H