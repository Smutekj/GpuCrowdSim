#pragma once

#include "System.h"
#include "Components.h"
class LayersHolder;


class SpriteSystem : public SystemI
{
public:
    SpriteSystem(utils::ContiguousColony<SpriteComponent, int> &comps, LayersHolder& layers);

    void preUpdate(float dt, EntityArray &entities) override;
    void postUpdate(float dt, EntityArray &entities) override;
    void update(float dt) override;

private:
    utils::ContiguousColony<SpriteComponent, int> &m_components;
    LayersHolder& m_layers;
};