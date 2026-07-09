#pragma once

#include "System.h"
#include "Components.h"
#include "Scheduler.h"
#include "PostBox.h"

class PostOffice;
class TimedEventSystem : public SystemI<TimedEventSystem, TimedEventComponent>
{
public:
    TimedEventSystem(PostOffice &messenger, Scheduler &scheduler);

    void preUpdate(float dt, EntityArray &entities);
    void postUpdate(float dt, EntityArray &entities);
    void update(float dt, EntityArray &entities);

    void initialize(PostOffice& messenger) override;

    Scheduler &getScheduler();

private:
    Scheduler &m_scheduler;
    std::unique_ptr<PostBox<ComponentErasedEvent<TimedEventComponent>>> m_component_listener;
};
