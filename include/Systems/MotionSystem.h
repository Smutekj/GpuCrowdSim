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


class NavigationSystem : public SystemI<NavigationSystem, NavigationComponent>
{
public:
    void preUpdate(float dt, EntityArray &entities) {}
    void postUpdate(float dt, EntityArray &entities) {};
    void update(float dt, EntityArray &entities);
    
    void draw(Renderer& canvas, EntityArray& entities);

private:
};

class GameWorld;
class BoidSystem : public SystemI<BoidSystem, BoidComponent>
{
public:
    BoidSystem(GameWorld &world);
    
    void preUpdate(float dt, EntityArray &entities);
    void postUpdate(float dt, EntityArray &entities);
    void update(float dt, EntityArray &entities);

private:
    void steer(BoidComponent &comp, Vec2 pos, Vec2 vel, int comp_id, float dt);

private:
    utils::SparseGridNeighbourSearcher<utils::Vector2f> m_neighbour_searcher;
    GameWorld &m_world;
};
