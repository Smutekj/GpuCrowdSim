#pragma once

#include "System.h"
#include "Components.h"

#include "Renderer.h"

//! TODO: what happens when a targeted entity dies? 
class TargetSystem : public SystemI
{
public:
    TargetSystem(utils::ContiguousColony<TargetComponent, int> &comps, EntityArray &entities);

    void preUpdate(float dt, EntityArray &entities) override;
    void postUpdate(float dt, EntityArray &entities) override;
    void update(float dt) override;

    void draw(Renderer& canvas);

private:
    EntityArray& m_entities;
    utils::ContiguousColony<TargetComponent, int> &m_components;
};
