#pragma once

#include <cstdint>
#include <functional>

#include "ObjectRegistry.h"
#include "Shape.h"

enum class ResolverType : uint32_t
{
    Player = 0,
    Obstacle,
    StaticObstacle,
    Pickup,
    Count,
};

struct CollisionComponent
{
    CollisionComponent() = default;
    explicit CollisionComponent(ResolverType type);
    CollisionComponent(ResolverType type, std::size_t vert_count);
    CollisionComponent(ResolverType type, std::initializer_list<utils::Vector2f> verts);

    // bool canCollide(const CollisionComponent &other) const
    // {
    //     return (static_cast<uint32_t>(resolver) & other.collides_with);
    // }

    std::size_t resolverId() const
    {
        return static_cast<std::size_t>(resolver);
    }

    ConvexPolygon shape;

    ObjectType type;

    ResolverType resolver;
    
    AABB bounding_rect_bvh;

    std::function<void(int, ObjectType)> on_collision = [](auto, auto) {};
};

struct CollisionData
{
    utils::Vector2f separation_axis;
    float minimum_translation = -1;
    utils::Vector2f contact_point = {0, 0};
    ResolverType other_type;
    bool belongs_to_a = true;
};
