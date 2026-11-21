#pragma once

#include <cstdint>
#include <functional>

#include "ObjectRegistry.h"
#include "Shape.h"
#include "Entity.h"
#include "Chunk.h"

enum class ResolverType : uint32_t
{
    Player = 0,
    Enemy,
    Projectile,
    EnemyProjectile,
    Obstacle,
    StaticObstacle,
    Pickup,
    Count,
};

struct Tile;

struct CollisionComponent
{
    inline static constexpr std::size_t COUNT = 3000;
    inline static int x = 0;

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
    bool collides_with_walls = true;

    ResolverType resolver;

    AABB bounding_rect_bvh;

    std::function<void(EntityId)> on_collision = [](EntityId) {};
    std::function<void(TileCoord, const Tile& tile)> on_wall_collision = [](TileCoord, const Tile& tile) {};
};

struct CollisionData
{
    utils::Vector2f separation_axis;
    float minimum_translation = -1;
    utils::Vector2f contact_point = {0, 0};
    ResolverType other_type;
    bool belongs_to_a = true;
};

struct PhysicsComponent
{
    inline static constexpr std::size_t COUNT = 3000;

    float mass = 1.f;
    float moment_of_inertia = 1.f;
    float angle_vel = 0.f;
    utils::Vector2f vel;
};