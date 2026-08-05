#pragma once

#include "AABB.h"

#include <Transform.h>

#include <array>



constexpr std::size_t MAX_POLYGON_VERTS = 16;

struct CollisionShape : public Transform
{
    virtual utils::Vector2f support(utils::Vector2f dir) const = 0;
    virtual ~CollisionShape() = default;

    AABB getBoundingRect() const;

    float angle_vel = 0.f;
    float mass = 1.f;
    float moment_of_inertia = 1.f;
    float friction_coeff = 0.3f;
    utils::Vector2f vel = {0.f, 0.f};
    utils::Vector2f acc = {0.f, 0.f};
};

class ConvexPolygon : public CollisionShape
{
public:
    explicit ConvexPolygon(std::size_t vert_count = 4);
    ConvexPolygon(std::size_t vert_count, std::initializer_list<utils::Vector2f> verts);

    utils::Vector2f support(utils::Vector2f dir) const override;
    utils::Vector2f getCenter() const;

    bool isIn(utils::Vector2f query) const;
    std::size_t supportIndex(utils::Vector2f dir) const;
    std::array<utils::Vector2f, MAX_POLYGON_VERTS> getVertsInWorld() const;

public:
    std::array<utils::Vector2f, MAX_POLYGON_VERTS> m_verts;
    std::size_t m_vert_count;
};

struct Ellipse : public CollisionShape
{
    utils::Vector2f support(utils::Vector2f dir) const override;
    utils::Vector2f getCenter() const;
};

struct CollisionInfo
{
    utils::Vector2f mvt = {0.f, 0.f};
    float separation_distance = -1.f; //!< negative means no intersection
    utils::Vector2f touch_point1 = {0.f, 0.f};
    utils::Vector2f touch_point2 = {0.f, 0.f};
    utils::Vector2f minkowski_point = {0.f, 0.f};
    std::vector<utils::Vector2f> simplex;
};
