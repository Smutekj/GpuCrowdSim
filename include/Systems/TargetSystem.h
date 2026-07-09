#pragma once

#include "Components.h"
#include "System.h"

class Renderer;

class TargetSystem : public SystemI<TargetSystem, TargetComponent>
{
public:
    TargetSystem() = default;
    
    void preUpdate(float dt, EntityArray &entities);
    void postUpdate(float dt, EntityArray &entities);
    void update(float dt, EntityArray &entities);

    void draw(Renderer &canvas);

private:
};
