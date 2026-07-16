#pragma once

#include "Components.h"
#include "System.h"


class MotionSystem : public SystemI<MotionSystem, MotionComponent>
{
public:
    void preUpdate(float dt, EntityArray &entities);
    void postUpdate(float dt, EntityArray &entities);
    void update(float dt, EntityArray &entities);

private:
};

class ParentOffsetSystem : public SystemI<ParentOffsetSystem, ParentOffsetComponent>
{
public:
    void preUpdate(float dt, EntityArray &entities){}
    void update(float dt, EntityArray &entities);
    void postUpdate(float dt, EntityArray &entities){}

private:
};

class NavigationSystem : public SystemI<NavigationSystem, NavigationComponent>
{
public:
    void preUpdate(float dt, EntityArray &entities){}
    void postUpdate(float dt, EntityArray &entities){};
    void update(float dt, EntityArray &entities);

private:
};
