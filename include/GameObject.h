#pragma once

#include <describe.hpp>

#include <Utils/Vector2.h>

#include "ObjectRegistry.h"

struct GameObjectSpec
{
    virtual ~GameObjectSpec() = default;

    utils::Vector2f pos = {0.f};
    utils::Vector2f size = {5.f};
    utils::Vector2f vel = {0.f};
    utils::Vector2f orient = {1.f, 0.f};
    float max_speed = 250.f;
    float max_acc = 70.f;

    TypeId obj_type = TypeId::Entity;
};
BOOST_DESCRIBE_STRUCT(GameObjectSpec, (), (pos, size, vel, orient, max_speed, obj_type));
