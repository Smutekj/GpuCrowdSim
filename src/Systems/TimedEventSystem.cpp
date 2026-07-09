#include "TimedEventSystem.h"

#include "PostOffice.h"

TimedEventSystem::TimedEventSystem(PostOffice &messenger)
{
    auto on_erasure = [this](ComponentErasedEvent<TimedEventComponent> event)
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
    m_scheduler.update(dt);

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
