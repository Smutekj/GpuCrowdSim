#pragma once

#include <span>
#include <tuple>

#include "Components.h"
#include "ComponentHolder.h"
#include "System.h"

class LayersHolder;

class SpriteSystem : public SystemI<SpriteSystem, SpriteComponent>
{
public:
    SpriteSystem(LayersHolder &layers);

    void preUpdate(float dt, EntityArray &entities);
    void postUpdate(float dt, EntityArray &entities);
    void update(float dt, EntityArray &entities);

private:
    LayersHolder &m_layers;
};

class RectSystem : public SystemI<RectSystem, RectComponent>
{
public:
    RectSystem(LayersHolder &layers);

    void preUpdate(float dt, EntityArray &entities);
    void postUpdate(float dt, EntityArray &entities);
    void update(float dt, EntityArray &entities);

private:
    LayersHolder &m_layers;
};