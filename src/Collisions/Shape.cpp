#include "Shape.h"

#include "Utils/RandomTools.h"

#include <numeric>
#include <limits>

using Vec2 = utils::Vector2f;

ConvexPolygon::ConvexPolygon(std::size_t vert_count,
                             std::initializer_list<utils::Vector2f> verts)
    : m_vert_count(vert_count)
{
    assert(vert_count == verts.size());
    std::copy(verts.begin(), verts.begin() + std::min(m_verts.size(), vert_count), m_verts.begin());
}

AABB CollisionShape::getBoundingRect() const
{
    AABB box;
    box.r_min.x = support({-1, 0}).x;
    box.r_max.x = support({+1, 0}).x;
    box.r_min.y = support({0, -1}).y;
    box.r_max.y = support({0, +1}).y;
    return box;
}

ConvexPolygon::ConvexPolygon(std::size_t vert_count)
    : m_vert_count(std::min(vert_count, MAX_POLYGON_VERTS))
{
    for (int i = 0; i < vert_count; ++i)
    {
        utils::Vector2f new_pos;
        new_pos.x = std::cos(i * 2.f * M_PI / vert_count + M_PI / vert_count);
        new_pos.y = std::sin(i * 2.f * M_PI / vert_count + M_PI / vert_count);
        m_verts[i] = new_pos / (std::cos(std::numbers::pi_v<float> / vert_count));
    }
}

bool ConvexPolygon::isIn(utils::Vector2f query) const
{
    auto verts = getVertsInWorld();
    for (std::size_t i = 0; i < m_vert_count; ++i)
    {
        auto curr = verts[i];
        auto next = verts[(i + 1) % m_vert_count];
        Vec2 norm = {next.y - curr.y, -next.x + curr.x};

        if (utils::dot(norm, query - curr) > 0.f)
        {
            return false;
        }
    }

    return true;
}

utils::Vector2f ConvexPolygon::support(utils::Vector2f dir) const
{
    utils::Vector2f dir_in_local = utils::rotate(dir, -getRotation());

    std::size_t max_vertex_ind = 0;
    float max_dist = -std::numeric_limits<float>::max();
    for (std::size_t vi = 0; vi < m_vert_count; ++vi)
    {
        float dist = utils::dot(m_verts[vi], dir_in_local);
        if (dist > max_dist)
        {
            max_dist = dist;
            max_vertex_ind = vi;
        }
    }

    utils::Vector2f max_vertex = m_verts.at(max_vertex_ind);
    utils::Vector2f vertex_in_world = {max_vertex.x * getScale().x, max_vertex.y * getScale().y};
    vertex_in_world = utils::rotate(vertex_in_world, getRotation());
    vertex_in_world += getPosition();
    return vertex_in_world;
}
std::size_t ConvexPolygon::supportIndex(utils::Vector2f dir) const
{
    utils::Vector2f dir_in_local = utils::rotate(dir, -getRotation());

    std::size_t max_vertex_ind = 0;
    float max_dist = -std::numeric_limits<float>::max();
    for (std::size_t vi = 0; vi < m_vert_count; ++vi)
    {
        float dist = utils::dot(m_verts[vi], dir_in_local);
        if (dist > max_dist)
        {
            max_dist = dist;
            max_vertex_ind = vi;
        }
    }
    return max_vertex_ind;
}

utils::Vector2f ConvexPolygon::getCenter() const
{
    return getPosition();
}

utils::Vector2f Ellipse::support(utils::Vector2f dir) const
{
    utils::Vector2f dir_in_local = utils::rotate(dir, -getRotation());

    float angle = (utils::dir2angle(dir_in_local)) * utils::to_radians;
    utils::Vector2f support_local = {std::cos(angle) * getScale().x, std::sin(angle) * getScale().y};
    utils::Vector2f support = utils::rotate(support_local, getRotation());
    return getPosition() + support;
}

utils::Vector2f Ellipse::getCenter() const
{
    return getPosition();
}

std::array<utils::Vector2f, MAX_POLYGON_VERTS> ConvexPolygon::getVertsInWorld() const
{
    std::array<utils::Vector2f, MAX_POLYGON_VERTS> verts;
    for (std::size_t vi = 0; vi < m_vert_count; ++vi)
    {
        Vec2 scaled_vert = {m_verts[vi].x * getScale().x, m_verts[vi].y * getScale().y};
        utils::Vector2f vert = utils::rotate(scaled_vert, getRotation());
        verts[vi] = {vert.x + getPosition().x, vert.y + getPosition().y};
    }
    return verts;
}
