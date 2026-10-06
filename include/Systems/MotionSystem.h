#pragma once

#include "Components.h"
#include "System.h"
#include "Utils/GridNeighbourSearcher.h"


class Renderer;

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
    void preUpdate(float dt, EntityArray &entities) {}
    void update(float dt, EntityArray &entities);
    void postUpdate(float dt, EntityArray &entities) {}

private:
};

class IntegrationSystem: public SystemI<IntegrationSystem, IntegrationComponent>
{
public:
    void preUpdate(float dt, EntityArray &entities) {}
    void update(float dt, EntityArray &entities){}
    void postUpdate(float dt, EntityArray &entities);

private:
};

class MagnetSystem : public SystemI<MagnetSystem, MagnetComponent>
{
public:
    void preUpdate(float dt, EntityArray &entities) {}
    void update(float dt, EntityArray &entities);
    void postUpdate(float dt, EntityArray &entities){}

private:
};

