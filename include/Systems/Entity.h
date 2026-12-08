#pragma once

#include <cstdint>

#include <array>

#include "Utils/Vector2.h"

enum class ObjectType : uint16_t
{

};

using EntityId = uint32_t;
constexpr EntityId MAX_ENTITY_COUNT = 1 << 14;
constexpr EntityId ROOT_ENTITY = MAX_ENTITY_COUNT;
constexpr EntityId NULL_ENTITY = MAX_ENTITY_COUNT + 1;
struct Entity
{
    utils::Vector2f pos = {0.f};
    utils::Vector2f scale = {1.f};
    utils::Vector2f vel = {0.f};
    utils::Vector2f acc = {0.f};
    // float orient;
    utils::Vector2f orient = {1.f, 0.f};

    EntityId parent = NULL_ENTITY;
    EntityId child = NULL_ENTITY;
    EntityId next = NULL_ENTITY;
    EntityId prev = NULL_ENTITY;

    uint8_t generation = 0u;
};

using Generation = uint8_t;
constexpr Generation getGeneration(const Entity &entity)
{
    return entity.generation;
}
using EntityArray = std::array<Entity, MAX_ENTITY_COUNT + 1>;