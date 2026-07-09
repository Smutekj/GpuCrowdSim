#include "TimedEventSystem.h"

#include "PostOffice.h"

TimedEventSystem::TimedEventSystem(PostOffice &messenger, Scheduler &scheduler)
    : m_scheduler(scheduler)
{
}

void TimedEventSystem::initialize(PostOffice &messenger)
{
    auto on_erasure = [this](const ComponentErasedEvent<TimedEventComponent> &event)
    {
        m_scheduler.cancelEvent(event.data.event_id);
    };
    m_component_listener = std::make_unique<PostBox<ComponentErasedEvent<TimedEventComponent>>>(messenger, on_erasure);
}

void TimedEventSystem::preUpdate(float dt, EntityArray &entities)
{
}

void TimedEventSystem::postUpdate(float dt, EntityArray &entities)
{
}

void TimedEventSystem::update(float dt, EntityArray &entities)
{
    for (auto it = begin(m_components); it != end(m_components); it++)
    {
        if (it->comp.event_id == NULL_TIME_EVENT)
        {
            continue;
        }
        if (m_scheduler.isCanceled(it->comp.event_id))
        {
            it->comp.event_id = NULL_TIME_EVENT;
        }
    }
}

Scheduler &TimedEventSystem::getScheduler()
{
    return m_scheduler;
}