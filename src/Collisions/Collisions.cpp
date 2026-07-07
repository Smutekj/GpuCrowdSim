#include "Collisions.h"

static constexpr float s_epsilon = 10.f * std::numeric_limits<float>::epsilon();

static utils::Vector2f perp(const utils::Vector2f &v)
{
    return {v.y, -v.x};
}

struct ShapeProjection
{
    float min_value = std::numeric_limits<float>::infinity();
    float max_value = -std::numeric_limits<float>::infinity();
};

static ShapeProjection projectShape(utils::Vector2f dir, const std::array<utils::Vector2f, MAX_POLYGON_VERTS> &verts, std::size_t vert_count)
{
    ShapeProjection proj;
    for (std::size_t v_ind = 0; v_ind < vert_count; ++v_ind)
    {
        float vert_proj = utils::dot(verts[v_ind], dir);
        proj.min_value = std::min(vert_proj, proj.min_value);
        proj.max_value = std::max(vert_proj, proj.max_value);
    }
    return proj;
}

static ShapeProjection projectShape(utils::Vector2f dir, const std::vector<utils::Vector2f> &verts)
{
    ShapeProjection proj;
    for (std::size_t v_ind = 0; v_ind < verts.size(); ++v_ind)
    {
        float vert_proj = utils::dot(verts[v_ind], dir);
        proj.min_value = std::min(vert_proj, proj.min_value);
        proj.max_value = std::max(vert_proj, proj.max_value);
    }
    return proj;
}

static float getShadowOverlap(ShapeProjection proj1, ShapeProjection proj2)
{
    float smaller_max = std::min(proj1.max_value, proj2.max_value);
    float bigger_min = std::max(proj1.min_value, proj2.min_value);
    return smaller_max - bigger_min;
}

void checkCollisionSAT(SATData &sat,
                       const std::array<utils::Vector2f, MAX_POLYGON_VERTS> &verts1, std::size_t vert_count1,
                       const std::array<utils::Vector2f, MAX_POLYGON_VERTS> &verts2, std::size_t vert_count2,
                       utils::Vector2f dr_centers)
{
    std::size_t min_overlap_vertex = 0;
    sat.penetration_depth = std::numeric_limits<float>::infinity();

    for (std::size_t v_id = 0; v_id < vert_count1; ++v_id)
    {
        const auto &curr = verts1[v_id];
        const auto &next = verts1[(v_id + 1) % vert_count1];
        utils::Vector2f edge_normal = perp(next - curr);
        edge_normal /= utils::norm(edge_normal);

        ShapeProjection proj1 = projectShape(edge_normal, verts1, vert_count1);
        ShapeProjection proj2 = projectShape(edge_normal, verts2, vert_count2);

        float overlap = getShadowOverlap(proj1, proj2);
        if (overlap <= sat.penetration_depth  && proj2.max_value > proj1.max_value )
        {
            // if (std::abs(overlap - sat.penetration_depth) >= s_epsilon || utils::dot(edge_normal, dr_centers) > 0.f)
            // {
                sat.minimum_translation_vector = edge_normal;
                sat.penetration_depth = overlap;
                sat.best_edge_shape_id = 0;
                sat.best_edge_id = v_id;
            // }
        }
    }

    //! they do not overlap in some direction, therefore they do not overlap at all
    if (sat.penetration_depth < 0.f)
    {
        sat.minimum_translation_vector = perp(verts1[(min_overlap_vertex + 1) % vert_count1] - verts1[min_overlap_vertex]);
        return;
    }

    for (std::size_t v_id = 0; v_id < vert_count2; ++v_id)
    {
        const auto &curr = verts2[v_id];
        const auto &next = verts2[(v_id + 1) % vert_count2];
        utils::Vector2f edge_normal = perp(next - curr);
        edge_normal /= utils::norm(edge_normal);

        ShapeProjection proj1 = projectShape(edge_normal, verts1, vert_count1);
        ShapeProjection proj2 = projectShape(edge_normal, verts2, vert_count2);

        float overlap = getShadowOverlap(proj1, proj2);

        if (overlap <= sat.penetration_depth && proj1.max_value > proj2.max_value )
        {
            // if (std::abs(overlap - sat.penetration_depth) >= s_epsilon || utils::dot(edge_normal, -dr_centers) > 0.f)
            // {
                sat.minimum_translation_vector = edge_normal;
                sat.penetration_depth = overlap;
                sat.best_edge_shape_id = 1;
                sat.best_edge_id = v_id;
            // }
        }
    }

    //! they do not overlap in some direction, therefore they do not overlap at all
    if (sat.penetration_depth < 0.f)
    {
        sat.minimum_translation_vector = perp(verts2[(min_overlap_vertex + 1) % vert_count2] - verts2[min_overlap_vertex]);
        return;
    }
    sat.penetration_depth /= utils::norm(sat.minimum_translation_vector);
}

void makeCollisionManifold(CollisionManifold &manifold, SATData &sat,
                           const std::array<utils::Vector2f, MAX_POLYGON_VERTS> &verts1,
                           std::size_t vert_count1,
                           const std::array<utils::Vector2f, MAX_POLYGON_VERTS> &verts2,
                           std::size_t vert_count2)
{
    if (sat.penetration_depth < 0.f) //! no collision, no manifold
    {
        return;
    }

    bool first_is_best = sat.best_edge_shape_id == 0;
    utils::Vector2f reference_normal = sat.minimum_translation_vector;
    std::size_t ref_vert_count = first_is_best ? vert_count1 : vert_count2;
    std::size_t inc_vert_count = first_is_best ? vert_count2 : vert_count1;
    const auto &ref_verts = first_is_best ? verts1 : verts2;
    const auto &inc_verts = first_is_best ? verts2 : verts1;

    //! find incidence edge
    std::size_t incidence_edge_id;
    utils::Vector2f incidence_normal;
    float min_normal_dir_measure = std::numeric_limits<float>::infinity();
    for (std::size_t v_id = 0; v_id < inc_vert_count; ++v_id)
    {
        const auto &curr = inc_verts[v_id];
        const auto &next = inc_verts[(v_id + 1) % inc_vert_count];
        utils::Vector2f edge_normal = perp(next - curr);
        edge_normal /= utils::norm(edge_normal);

        float new_normal_dir_measure = utils::dot(edge_normal, reference_normal);
        if (new_normal_dir_measure < min_normal_dir_measure)
        {
            min_normal_dir_measure = new_normal_dir_measure;
            incidence_edge_id = v_id;
            incidence_normal = edge_normal;
        }
    }
    //! cut incidence by the reference edge
    utils::Vector2f inc_v1 = inc_verts[incidence_edge_id];
    utils::Vector2f inc_v2 = inc_verts[(incidence_edge_id + 1) % inc_vert_count];

    utils::Vector2f ref_v0 = ref_verts[(sat.best_edge_id - 1 + ref_vert_count) % ref_vert_count];
    utils::Vector2f ref_v1 = ref_verts[sat.best_edge_id];
    utils::Vector2f ref_v2 = ref_verts[(sat.best_edge_id + 1) % ref_vert_count];
    utils::Vector2f ref_v3 = ref_verts[(sat.best_edge_id + 2) % ref_vert_count];

    manifold.ref_v1 = ref_v1;
    manifold.ref_v2 = ref_v2;

    utils::Vector2f clip_line_norm1 = -perp(ref_v1 - ref_v0);
    utils::Vector2f clip_line_norm2 = -perp(ref_v3 - ref_v2);

    auto clip_edge = [](utils::Vector2f &v1, utils::Vector2f &v2, utils::Vector2f clip_line_point, utils::Vector2f clip_line_normal)
    {
        float dot_v1_normal = utils::dot(v1 - clip_line_point, clip_line_normal);
        float dot_v2_normal = utils::dot(v2 - clip_line_point, clip_line_normal);
        utils::Vector2f dr = v2 - v1;
        float dot_v2v1_normal = utils::dot(dr, clip_line_normal);
        if (dot_v1_normal <= 0.f && std::abs(dot_v2v1_normal) > 0.000001f) //! clip if on opposing side of line
        {
            float alpha = -dot_v1_normal / dot_v2v1_normal;
            v1 = v1 + alpha * dr;
        }
        if (dot_v2_normal <= 0.f && std::abs(dot_v2v1_normal) > 0.000001f) //! clip if on opposing side of line
        {
            float alpha = -dot_v2_normal / dot_v2v1_normal;
            v2 = v2 + alpha * dr;
        }
    };

    clip_edge(inc_v1, inc_v2, ref_v0, clip_line_norm1);
    clip_edge(inc_v1, inc_v2, ref_v3, clip_line_norm2);

    manifold.inc_v1 = inc_v1;
    manifold.inc_v2 = inc_v2;

    manifold.incidence_edge_normal = perp(inc_v2 - inc_v1);
    manifold.incidence_edge_normal /= utils::norm(manifold.incidence_edge_normal);

    manifold.reference_edge_normal = perp(ref_v2 - ref_v1);
    manifold.reference_edge_normal /= utils::norm(manifold.reference_edge_normal);

    float dot_i1_refnorm = utils::dot(inc_v1 - ref_v1, reference_normal); //! negative dot product means incidence point is below reference edge
    float dot_i2_refnorm = utils::dot(inc_v2 - ref_v1, reference_normal);

    manifold.point_count = 0;
    if (dot_i1_refnorm <= 0.f)
    {
        float penetration = utils::dot(inc_v1 - ref_v1, -reference_normal);
        manifold.points[manifold.point_count] = {inc_v1, penetration};
        manifold.point_count++;
    }
    if (dot_i2_refnorm <= 0.f)
    {
        float penetration = utils::dot(inc_v2 - ref_v1, -reference_normal);
         manifold.points[manifold.point_count] = {inc_v2, penetration};
        manifold.point_count++;
    }
}