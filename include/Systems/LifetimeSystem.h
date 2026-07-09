#pragma once

#include "Components.h"
#include "System.h"

class PostOffice;
class LifetimeSystem : public SystemI<LifetimeSystem, LifetimeComponent>
{
public:
    LifetimeSystem(PostOffice &messenger);
    
    void preUpdate(float dt, EntityArray &entities);
    void postUpdate(float dt, EntityArray &entities);
    void update(float dt, EntityArray &entities);

private:
    PostOffice &m_messenger;
};
