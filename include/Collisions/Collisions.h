#pragma once

#include <Utils/Vector2.h>

#include "Shape.h"

#include <array>

struct SATData
{
    std::size_t best_edge_shape_id = 0;
    std::size_t best_edge_id = 0;
    float penetration_depth = -1;
    utils::Vector2f minimum_translation_vector;
};
struct EdgeId
{
    std::size_t shape_id;
    std::size_t vert_id;
};
struct ManifoldPoint
{
    utils::Vector2f point;
    float penetration;
};

struct Edge
{
    utils::Vector2f vertex;
    utils::Vector2f normal;
    std::size_t v_ind;
};

struct CollisionResolutionData
{
    std::array<utils::Vector2f, 2> col_points;
    std::array<utils::Vector2f, 2> impulse;
    std::array<float, 2> rot_impulse;
};

struct CollisionManifold
{
    std::array<ManifoldPoint, 3> points;
    std::array<EdgeId, 3> edge_ids; //! this tells us from which shape and which edge the point is coming from
    int point_count = 0;
    utils::Vector2f inc_v1;
    utils::Vector2f inc_v2;
    utils::Vector2f ref_v1;
    utils::Vector2f ref_v2;
    utils::Vector2f incidence_edge_normal;
    utils::Vector2f reference_edge_normal;
    float penetration;
    bool first_is_reference = true;

    std::array<float, 2> normal_impulse_sum = {0, 0};
    std::array<float, 2> tangent_impulse_sum = {0, 0};

    int ref_entity = -1;
    int inc_entity = -1;

    CollisionResolutionData res1;
    CollisionResolutionData res2;
};

void checkCollisionSAT(SATData &sat,
                       const std::array<utils::Vector2f, MAX_POLYGON_VERTS> &verts1, std::size_t vert_count1,
                       const std::array<utils::Vector2f, MAX_POLYGON_VERTS> &verts2, std::size_t vert_count2,
                       utils::Vector2f dr_centers);

void makeCollisionManifold(CollisionManifold &manifold, SATData &sat,
                           const std::array<utils::Vector2f, MAX_POLYGON_VERTS> &verts1,
                           std::size_t vert_count1,
                           const std::array<utils::Vector2f, MAX_POLYGON_VERTS> &verts2,
                           std::size_t vert_count2);
