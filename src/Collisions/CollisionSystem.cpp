#include "CollisionSystem.h"

#include <glm/mat3x3.hpp>

#include "GameObject.h"
#include "Systems/System.h"
#include "Utils/Time.h"
#include "Utils/Logging.h"

namespace collisions
{

    CollisionSystem::CollisionSystem(PostOffice &messenger,
                                     utils::ContiguousColony<CollisionComponent, int> &comps,
                                     utils::ContiguousColony<PhysicsComponent, int> &p_comps)
        : p_post_office(&messenger),
          m_components(comps),
          m_components_physics(p_comps)
    {
    }

    void CollisionSystem::insertObject(GameObject &object)
    {
        auto obj_id = object.getId();
        TypeId obj_type = object.getType();
        CollisionComponent &comp = m_components.get(obj_id);
        comp.type = obj_type;
        auto bounding_rect = comp.shape.getBoundingRect().inflate(1.5f);

        // m_object_type2tree[obj_type].addObject(bounding_rect, obj_id);
        m_resolver_trees[comp.resolverId()].addObject(bounding_rect, obj_id);
        m_collision_tree.addObject(bounding_rect, obj_id);
    }

    void CollisionSystem::removeObject(GameObject &object)
    {
        CollisionComponent &comp = m_components.get(object.getId());
        m_resolver_trees.at(comp.resolverId()).removeObject(object.getId());
        m_collision_tree.removeObject(object.getId());

        if (m_welds.contains(object.getId()))
        {
            auto weld = m_welds.get(object.getId());
            if (m_welds.contains(weld.ent_id1))
            {
                m_welds.erase(weld.ent_id1);
            }
            if (m_welds.contains(weld.ent_id2))
            {
                m_welds.erase(weld.ent_id2);
            }
        }
    }
    void CollisionSystem::preUpdate(float dt, EntityArray &entities)

    {
        auto tic = utils::timeNow();

        auto &comps = m_components.data;
        auto &comp_ids = m_components.data_ind2id;
        for (std::size_t comp_id = 0; comp_id < comps.size(); ++comp_id)
        {
            auto &comp = comps[comp_id];
            comp.shape.setPosition(entities.at(comp_ids.at(comp_id)).pos);
            comp.shape.setScale(entities.at(comp_ids.at(comp_id)).scale);
            comp.shape.setRotation(utils::dir2angle(entities.at(comp_ids.at(comp_id)).orient));
        }

        preUpdateMulti(dt, entities);
        // preUpdateSingle(dt, entities);
    }

    void CollisionSystem::preUpdateSingle(float dt, EntityArray &entities)
    {
        auto tic = utils::timeNow();

        auto &comps = m_components.data;
        auto &comp_ids = m_components.data_ind2id;

        for (std::size_t comp_id = 0; comp_id < comps.size(); ++comp_id)
        {
            //! update the tree if the entity moved outside of it's BoundingBox
            auto &comp = comps[comp_id];
            auto entity_ind = comp_ids.at(comp_id);

            auto fitting_rect = comp.shape.getBoundingRect();
            auto big_bounding_rect = m_collision_tree.getObjectRect(entity_ind);

            //! if object moved in a way that rect in the collision tree does not fully contain it
            if (makeUnion(fitting_rect, big_bounding_rect).getVolume() > big_bounding_rect.getVolume())
            {
                m_collision_tree.removeObject(entity_ind);
                m_collision_tree.addObject(fitting_rect.inflate(1.5f), entity_ind);
            }
        }
        // LOGI("collision fix tree Single: %f ms", utils::getDt(utils::timeNow(), tic));
        tic = utils::timeNow();

        m_manifolds.clear();

        //! broad phase
        for (std::size_t comp_id = 0; comp_id < comps.size(); ++comp_id)
        {
            auto &comp = comps[comp_id];
            auto entity_ind = comp_ids.at(comp_id);

            std::vector<int> close_entity_inds = m_collision_tree.findIntersectingLeavesObject(entity_ind);

            if (close_entity_inds.empty())
            {
                continue;
            }

            //! filter by resolver type
            std::size_t last_id = close_entity_inds.size() - 1;
            std::size_t i = 0;
            while (i <= last_id)
            {
                CollisionComponent &comp_other = m_components.get(close_entity_inds.at(i));
                // if (!comp.canCollide(comp_other))
                // {
                //     std::swap(close_entity_inds.at(i), close_entity_inds.at(last_id));
                //     last_id--;
                // }
                // else
                // {
                //     i++;
                // }
            }
        }
        // LOGI("colision narrow phase Single: %f ms", utils::getDt(utils::timeNow(), tic));
    }

    void CollisionSystem::preUpdateMulti(float dt, EntityArray &entities)
    {
        auto tic = utils::timeNow();

        auto &comps = m_components.data;
        auto &comp_ids = m_components.data_ind2id;

        for (std::size_t comp_id = 0; comp_id < comps.size(); ++comp_id)
        {
            //! update the tree if the entity moved outside of it's BoundingBox
            CollisionComponent &comp = comps[comp_id];
            int entity_ind = comp_ids.at(comp_id);

            BoundingVolumeTree &collision_tree = m_resolver_trees.at(comp.resolverId());
            AABB fitting_rect = comp.shape.getBoundingRect();

            //! if object moved in a way that rect in the collision tree does not fully contain it
            if (makeUnion(fitting_rect, comp.bounding_rect_bvh).getVolume() > comp.bounding_rect_bvh.getVolume())
            {
                comp.bounding_rect_bvh = fitting_rect.inflate(1.5f);
                collision_tree.removeObject(entity_ind);
                collision_tree.addObject(comp.bounding_rect_bvh, entity_ind);
            }
        }
        // LOGI("collision fix tree: %f ms", utils::getDt(utils::timeNow(), tic));
        tic = utils::timeNow();

        m_manifolds.clear();

        for (auto &[type1, type2, callback] : m_resolvers)
        {
            std::vector<std::pair<int, int>> close_pairs;
            if (type1 == type2)
            {
                close_pairs = m_resolver_trees.at((int)type1).findClosePairsWithin();
            }
            else
            {
                close_pairs = m_resolver_trees.at((int)type1).findClosePairsWith2(m_resolver_trees.at((int)type2));
            }
            narrowPhase(close_pairs, entities, callback);
        }

        // LOGI("colision narrow phase: %f ms", utils::getDt(utils::timeNow(), tic));
    }

    void CollisionSystem::narrowPhase(const std::vector<std::pair<int, int>> &colliding_pairs,
                                      EntityArray &entities, CollisionCallbackT &callback)
    {
        for (auto [i1, i2] : colliding_pairs)
        {
            assert(i1 != i2); //! no self collisions and evaluate each collision once

            auto &obj1 = entities.at(i1);
            auto &obj2 = entities.at(i2);

            CollisionComponent &comp1 = m_components.get(i1);
            CollisionComponent &comp2 = m_components.get(i2);
            ConvexPolygon &shape1 = comp1.shape;
            ConvexPolygon &shape2 = comp2.shape;

            SATData sat;
            auto verts1 = shape1.getVertsInWorld();
            auto verts2 = shape2.getVertsInWorld();
            checkCollisionSAT(sat,
                              verts1, shape1.m_vert_count,
                              verts2, shape2.m_vert_count,
                              shape2.getPosition() - shape1.getPosition());
            if (sat.penetration_depth > 0.f)
            {
                CollisionData c_data;
                c_data.minimum_translation = sat.penetration_depth;

                CollisionManifold manifold;
                makeCollisionManifold(manifold, sat, verts1, shape1.m_vert_count, verts2, shape2.m_vert_count);
                manifold.penetration = sat.penetration_depth;
                manifold.first_is_reference = sat.best_edge_shape_id == 0;
                manifold.reference_edge_normal = sat.minimum_translation_vector;
                manifold.ref_entity = manifold.first_is_reference ? i1 : i2;
                manifold.inc_entity = manifold.first_is_reference ? i2 : i1;
                c_data.separation_axis = manifold.first_is_reference ? sat.minimum_translation_vector : -sat.minimum_translation_vector;
                if (m_components_physics.contains(i1) && m_components_physics.contains(i2))
                {
                    m_manifolds.push_back(manifold);
                }
                callback(obj1, obj2, c_data);

                // c_data.other_type = comp2.resolver;
                // obj1.onCollisionWith(obj2, c_data);
                // c_data.other_type = comp1.resolver;
                // obj2.onCollisionWith(obj1, c_data);
            }
        }
    }

    std::vector<CollisionComponent *> CollisionSystem::findIntersections(std::vector<ResolverType> types, ConvexPolygon collision_body)
    {
        std::vector<CollisionComponent *> collision_ids;

        auto collision_body_verts = collision_body.getVertsInWorld();
        for (ResolverType type : types)
        {
            auto nearest_inds = m_resolver_trees.at((int)type).findIntersectingLeaves(collision_body.getBoundingRect());
            auto points = collision_body.getVertsInWorld();

            for (auto ind : nearest_inds)
            {
                auto &collision_comp = m_components.get(ind);

                auto vert_count = collision_comp.shape.m_vert_count;
                auto verts = collision_comp.shape.getVertsInWorld();
                SATData sat;
                checkCollisionSAT(sat,
                                  verts, vert_count,
                                  collision_body_verts, collision_body.m_vert_count,
                                  collision_body.getPosition() - collision_comp.shape.getPosition());
                if (sat.penetration_depth > 0.f)
                {
                    collision_ids.push_back(&collision_comp);
                }
            }
        }
        return collision_ids;
    }
    std::vector<int> CollisionSystem::findIntersectionsEntities(std::vector<ResolverType> types, ConvexPolygon collision_body)
    {
        std::vector<int> collision_ids;

        auto collision_body_verts = collision_body.getVertsInWorld();
        for (ResolverType type : types)
        {
            auto nearest_inds = m_resolver_trees.at((int)type).findIntersectingLeaves(collision_body.getBoundingRect());
            auto points = collision_body.getVertsInWorld();

            for (auto ind : nearest_inds)
            {
                auto &collision_comp = m_components.get(ind);

                auto vert_count = collision_comp.shape.m_vert_count;
                auto verts = collision_comp.shape.getVertsInWorld();
                SATData sat;
                checkCollisionSAT(sat,
                                  verts, vert_count,
                                  collision_body_verts, collision_body.m_vert_count,
                                  collision_body.getPosition() - collision_comp.shape.getPosition());
                if (sat.penetration_depth > 0.f)
                {
                    collision_ids.emplace_back(ind);
                }
            }
        }
        return collision_ids;
    }

    RayCastResult CollisionSystem::findClosestIntesection(ResolverType type,
                                                          utils::Vector2f at,
                                                          utils::Vector2f dir,
                                                          float length,
                                                          std::function<bool(CollisionComponent &, int)> filter)

    {
        RayCastResult result = {.entity_id = -1,
                                .distance = length, // std::numeric_limits<float>::max(),
                                .hit = at + dir * length};

        auto inters = m_resolver_trees.at((int)type).rayCast(at, dir, length);
        for (int ent_ind : inters)
        {
            CollisionComponent &comp = m_components.get(ent_ind);
            auto &shape = comp.shape;
            auto points = shape.getVertsInWorld();

            if (!filter(comp, ent_ind))
            {
                continue;
            }

            for (std::size_t i = 0; i < shape.m_vert_count; ++i)
            {
                utils::Vector2f r1 = points.at(i);
                utils::Vector2f r2 = points.at((i + 1) % shape.m_vert_count);

                utils::Vector2f segment_intersection;
                if (utils::segmentsIntersect(r1, r2, at, at + dir * length, segment_intersection))
                {
                    auto new_dist = dist(segment_intersection, at);
                    if (new_dist < result.distance)
                    {
                        result.distance = new_dist;
                        result.entity_id = ent_ind;
                        result.hit = segment_intersection;
                    }
                }
            }
        }
        return result;
    }

    void drawShape(Renderer &canvas, ConvexPolygon &shape)
    {
        std::size_t vert_count = shape.m_vert_count;
        auto points = shape.getVertsInWorld();

        for (int i = 0; i < vert_count; ++i)
        {
            canvas.drawLineBatched(points[i], points[(i + 1) % vert_count], 0.25, {0, 1., 0., 1.});
        }
    }

    void drawComponent(CollisionComponent &comp, Renderer &canvas)
    {
        drawShape(canvas, comp.shape);

        // AABB rect = comp.shape.getBoundingRect();
        // Vec2 size = rect.r_max - rect.r_min;
        // canvas.drawLineBatched(rect.r_min, rect.r_min + Vec2{size.x, 0}, 1, Color{1, 1, 0, 1});
        // canvas.drawLineBatched(rect.r_min + Vec2{size.x, 0}, rect.r_min + Vec2{size.x, size.y}, 1, Color{1, 1, 0, 1});
        // canvas.drawLineBatched(rect.r_min + Vec2{size.x, size.y}, rect.r_min + Vec2{0, size.y}, 1, Color{1, 1, 0, 1});
        // canvas.drawLineBatched(rect.r_min + Vec2{0, size.y}, rect.r_min + Vec2{0, 0}, 1, Color{1, 1, 0, 1});
    }

    void CollisionSystem::draw(Renderer &canvas, EntityArray &entities)
    {
        for (std::size_t comp_id = 0; comp_id < m_components.data.size(); comp_id++)
        {
            drawComponent(m_components.data[comp_id], canvas);
        }
        for (auto &manifold : m_manifolds)
        {
            Entity &inc = entities.at(manifold.inc_entity);
            Entity &ref = entities.at(manifold.ref_entity);

            auto inc_normal = manifold.incidence_edge_normal;
            auto ref_normal = manifold.reference_edge_normal;

            int point_count = manifold.point_count;
            Vec2 col_point = {0.f};
            for (int i = 0; i < point_count; ++i)
            {
                canvas.drawCricleBatched(manifold.points.at(i).point, 2, Color(0, 1, 0, 1));
                col_point += manifold.points.at(i).point;
            }
            col_point /= point_count;
            canvas.drawLineBatched(col_point, col_point + inc_normal * 20, 1, {0, 1, 1, 1});
            canvas.drawLineBatched(manifold.inc_v1, manifold.inc_v2, 1, Color(0, 1, 1, 1));
            canvas.drawLineBatched(col_point, col_point + ref_normal * 20, 1, Color(1, 0, 0, 1));
            canvas.drawLineBatched(manifold.ref_v1, manifold.ref_v2, 1, Color(1, 0, 0, 1));
        }
        // for (auto &weld : m_welds.data)
        // {
        //     auto &obj1 = *entities.at(weld.ent_id1);
        //     auto &obj2 = *entities.at(weld.ent_id2);
        //     auto &shape1 = m_components_physics.get(weld.ent_id1);
        //     auto &shape2 = m_components_physics.get(weld.ent_id2);
        //     Vec2 c1 = obj1.getPosition();
        //     Vec2 c2 = obj2.getPosition();
        //     Vec2 &v1 = obj1.m_vel;
        //     Vec2 &v2 = obj2.m_vel;
        //     float &w1 = shape1.angle_vel;
        //     float &w2 = shape2.angle_vel;
        //     float I1 = shape1.moment_of_inertia;
        //     float I2 = shape2.moment_of_inertia;
        //     float m1 = shape1.mass;
        //     float m2 = shape2.mass;

        //     Vec2 r1 = utils::rotate(weld.connection_point1, obj1.getAngle());
        //     // r1 = {connection_point_world1.x * obj1.getSize().x / 2.f, connection_point_world1.y * obj1.getSize().y / 2.f};
        //     Vec2 r2 = utils::rotate(weld.connection_point2, obj2.getAngle());
        //     // r2 = {r2.x * obj2.getSize().x / 2.f, r2.y * obj2.getSize().y / 2.f};
        //     Vec2 p1 = c1 + r1;
        //     Vec2 p2 = c2 + r2;
        //     canvas.drawCricleBatched(p1, 5, {1, 1, 1, 1});
        //     canvas.drawCricleBatched(p2, 5, {1, 1, 1, 1});
        // }

        //! draw physics collisions
        // for (auto &[obj1, obj2, c_data] : collisions)
        // {
        //     canvas.drawCricleBatched(obj1->getPosition(), 2., {1, 0, 0, 1});
        //     canvas.drawCricleBatched(obj2->getPosition(), 2., {0, 1, 1, 1});

        //     //! separation axis
        //     canvas.drawLineBatched(c_data.contact_point, c_data.contact_point + 10. * c_data.separation_axis, 0.2, {0, 0, 1, 1});
        // }
    }

    void CollisionSystem::registerResolver(ResolverType type_a, ResolverType type_b, CollisionCallbackT callback)
    {
        if (!callback)
        {
            //! let objects deal with collisions themselves by deafult
            callback = [type_a, type_b](auto &, auto &, auto)
            {
                // obj_a.onCollisionWith(obj_b, c_data);
                // obj_b.onCollisionWith(obj_a, c_data);
            };
        }

        //! write out warning if the resolver already exists
        for (auto [type1, type2, _] : m_resolvers)
        {
            if ((type1 == type_a && type2 == type_b) ||
                (type2 == type_a && type1 == type_b))
            {
                LOGW("WARNING: Resolver with types: %d, %d already exists!", (int)type_a, (int)type_b);
                return;
            }
        }
        m_resolvers.emplace_back(type_a, type_b, callback);
    }

    static utils::Vector2f perp(const utils::Vector2f &v)
    {
        return {v.y, -v.x};
    }
    void resolveContactPointNormal(utils::Vector2f contact_point,
                                   float &impulse_sum,
                                   utils::Vector2f n,
                                   Entity &obj1,
                                   Entity &obj2,
                                   PhysicsComponent &shape1,
                                   PhysicsComponent &shape2,
                                   float restition_coeff,
                                   float b)
    {
        Vec2 r1 = obj1.pos;
        Vec2 r2 = obj2.pos;
        Vec2 v1 = obj1.vel;
        Vec2 v2 = obj2.vel;

        float &w1 = shape1.angle_vel;
        float &w2 = shape2.angle_vel;
        float I1 = shape1.moment_of_inertia;
        float I2 = shape2.moment_of_inertia;
        float m1 = shape1.mass;
        float m2 = shape2.mass;
        if (m1 == std::numeric_limits<float>::infinity() &&
            m2 == std::numeric_limits<float>::infinity())
        {
            return;
        }

        Vec2 r1_contact = contact_point - r1;
        Vec2 r2_contact = contact_point - r2;

        Vec2 v_contact1 = v1 + w1 * perp(r1_contact);
        Vec2 v_contact2 = v2 + w2 * perp(r2_contact);
        Vec2 v_rel_contact = v_contact2 - v_contact1;

        float r1_contact_x_n = utils::cross(r1_contact, -n);
        float r2_contact_x_n = utils::cross(r2_contact, n);

        float inv_mass1 = 1. / m1 + (r1_contact_x_n * r1_contact_x_n) / I1;
        float inv_mass2 = 1. / m2 + (r2_contact_x_n * r2_contact_x_n) / I2;
        float effective_mass_inverse = inv_mass1 + inv_mass2;

        float J_dot_V = -utils::dot(v1, n) + utils::dot(v2, n) + w1 * r1_contact_x_n + w2 * r2_contact_x_n;
        b += restition_coeff * (J_dot_V) * (J_dot_V < 0.f);
        float lambda = -(J_dot_V + b) / effective_mass_inverse;

        float old_normal_impulse_sum = impulse_sum;
        impulse_sum += lambda;
        impulse_sum = std::max(0.f, impulse_sum);
        float impulse = impulse_sum - old_normal_impulse_sum;

        v1 = v1 - impulse * n / m1;
        v2 = v2 + impulse * n / m2;

        w1 = w1 + impulse * r1_contact_x_n / I1;
        w2 = w2 + impulse * r2_contact_x_n / I2;

        obj1.vel = v1;
        obj2.vel = v2;
    }

    void resolveHinge(DoubleJoint &joint,
                      GameObject &obj1,
                      GameObject &obj2,
                      PhysicsComponent &shape1,
                      PhysicsComponent &shape2,
                      float dt)
    {
        Vec2 r1 = obj1.getPosition();
        Vec2 r2 = obj2.getPosition();
        Vec2 &v1 = obj1.m_vel;
        Vec2 &v2 = obj2.m_vel;
        float &w1 = shape1.angle_vel;
        float &w2 = shape2.angle_vel;
        float I1 = shape1.moment_of_inertia;
        float I2 = shape2.moment_of_inertia;
        float m1 = shape1.mass;
        float m2 = shape2.mass;

        float angle_diff = utils::radians(obj1.getAngle() - obj2.getAngle());

        float inv_mass1 = 1. / I1;
        float inv_mass2 = 1. / I2;
        float effective_mass_inverse = inv_mass1 + inv_mass2;

        float J_dot_V = w1 - w2;
        float b = angle_diff;
        float lambda = -(J_dot_V + b / dt * 0.7) / effective_mass_inverse;

        float old_normal_impulse_sum = joint.angle_impulse_sum;
        joint.angle_impulse_sum += lambda;
        // joint.impulse_sum = std::max(0.f, joint.impulse_sum);
        float impulse = joint.angle_impulse_sum - old_normal_impulse_sum;

        w1 = w1 + impulse / I1;
        w2 = w2 - impulse / I2;
    }
    void resolveWeld(DoubleJoint &joint,
                     Entity &obj1,
                     Entity &obj2,
                     PhysicsComponent &shape1,
                     PhysicsComponent &shape2,
                     float dt)
    {
        Vec2 c1 = obj1.pos;
        Vec2 c2 = obj2.pos;
        Vec2 &v1 = obj1.vel;
        Vec2 &v2 = obj2.vel;
        float &w1 = shape1.angle_vel;
        float &w2 = shape2.angle_vel;
        float I1 = shape1.moment_of_inertia;
        float I2 = shape2.moment_of_inertia;
        float m1 = shape1.mass;
        float m2 = shape2.mass;

        Vec2 r1 = utils::rotate(joint.connection_point1, obj1.orient);
        Vec2 r2 = utils::rotate(joint.connection_point2, obj2.orient);
        Vec2 p1 = c1 + r1;
        Vec2 p2 = c2 + r2;
        Vec2 dr = p1 - p2;
        float contact_distance = utils::norm(dr);
        dr /= contact_distance;

        // float contanct_angle = utils::dir2angle(dr) - obj1.getAngle();

        Vec2 v_contact1 = v1 + w1 * perp(-r1);
        Vec2 v_contact2 = v2 + w2 * perp(-r2);

        glm::mat3 K;
        K[0][0] = 1.f / m1 + 1.f / m2 + r1.y * r1.y / I1 + r2.y * r2.y / I2;
        K[1][0] = -r1.y * r1.x / I1 - r2.y * r2.x / I2;
        K[2][0] = -r1.y / I1 - r2.y / I2;

        K[0][1] = -r1.y * r1.x / I1 - r2.y * r2.x / I2;
        K[1][1] = 1.f / m1 + 1.f / m2 + r1.x * r1.x / I1 + r2.x * r2.x / I2;
        K[2][1] = +r1.x / I1 + r2.x / I2;

        K[0][2] = -r1.y / I1 - r2.y / I2;
        K[1][2] = +r1.x / I1 + r2.x / I2;
        K[2][2] = 1.f / I1 + 1.f / I2;

        glm::vec3 b = {
            v_contact2.x - v_contact1.x,
            v_contact2.y - v_contact1.y,
            w2 - w1};
        glm::vec3 new_lambda = glm::inverse(K) * b;

        float old_impulse_sumx = joint.impulse_sum;
        float old_impulse_sumy = joint.orient_impulse_sum;
        float old_impulse_sumz = joint.angle_impulse_sum;
        joint.impulse_sum += new_lambda.x;
        joint.orient_impulse_sum += new_lambda.y;
        joint.angle_impulse_sum += new_lambda.z;
        // joint.impulse_sum = std::max(0.f, joint.impulse_sum);
        glm::vec3 lambda = {
            joint.impulse_sum - old_impulse_sumx,
            joint.orient_impulse_sum - old_impulse_sumy,
            joint.angle_impulse_sum - old_impulse_sumz,
        };

        v1 = v1 + Vec2{lambda.x / m1, lambda.y / m1};
        w1 = w1 + (-lambda.x * r1.y + lambda.y * r1.x + lambda.z) / I1;
        v2 = v2 - Vec2{lambda.x / m2, lambda.y / m2};
        w2 = w2 - (-lambda.x * r2.y + lambda.y * r2.x + lambda.z) / I2;
    }
    void resolveJoint(DoubleJoint &joint,
                      Entity &obj1,
                      Entity &obj2,
                      PhysicsComponent &shape1,
                      PhysicsComponent &shape2,
                      float dt)
    {
        Vec2 r1 = obj1.pos;
        Vec2 r2 = obj2.pos;
        Vec2 &v1 = obj1.vel;
        Vec2 &v2 = obj2.vel;
        float &w1 = shape1.angle_vel;
        float &w2 = shape2.angle_vel;
        float I1 = shape1.moment_of_inertia;
        float I2 = shape2.moment_of_inertia;
        float m1 = shape1.mass;
        float m2 = shape2.mass;

        Vec2 connection_point_world1 = utils::rotate(joint.connection_point1, obj1.orient);
        connection_point_world1 = {connection_point_world1.x * obj1.scale.x, connection_point_world1.y * obj1.scale.y};
        Vec2 connection_point_world2 = utils::rotate(joint.connection_point2, obj2.orient);
        connection_point_world2 = {connection_point_world2.x * obj2.scale.x, connection_point_world2.y * obj2.scale.y};
        Vec2 contact_point1 = connection_point_world1 + r1;
        Vec2 contact_point2 = connection_point_world2 + r2;
        Vec2 dr = contact_point1 - contact_point2;
        float contact_distance = utils::norm(dr);
        dr /= contact_distance;

        // float contanct_angle = utils::dir2angle(dr) - obj1.getAngle();

        Vec2 r1_contact = contact_point1 - r1;
        Vec2 r2_contact = contact_point2 - r2;

        Vec2 v_contact1 = v1 + w1 * perp(r1_contact);
        Vec2 v_contact2 = v2 + w2 * perp(r2_contact);

        float r1_contact_x_n = utils::cross(r1_contact, -dr);
        float r2_contact_x_n = utils::cross(r2_contact, dr);

        float inv_mass1 = 1. / m1 + (r1_contact_x_n * r1_contact_x_n) / I1;
        float inv_mass2 = 1. / m2 + (r2_contact_x_n * r2_contact_x_n) / I2;
        float effective_mass_inverse = inv_mass1 + inv_mass2;

        float J_dot_V = -utils::dot(v1, dr) + w1 * r1_contact_x_n - utils::dot(v2, -dr) + w2 * r2_contact_x_n;
        float b = (joint.length - contact_distance);
        float lambda = -(J_dot_V + b / dt * 0.7) / effective_mass_inverse;

        float old_normal_impulse_sum = joint.impulse_sum;
        joint.impulse_sum += lambda;
        // joint.impulse_sum = std::max(0.f, joint.impulse_sum);
        float impulse = joint.impulse_sum - old_normal_impulse_sum;

        v1 = v1 - impulse * dr / m1;
        w1 = w1 + impulse * r1_contact_x_n / I1;
        v2 = v2 + impulse * dr / m2;
        w2 = w2 + impulse * r2_contact_x_n / I2;
    }
    void resolveJointOrientation(DoubleJoint &joint,
                                 GameObject &obj1,
                                 GameObject &obj2,
                                 PhysicsComponent &shape1,
                                 PhysicsComponent &shape2,
                                 float dt)
    {
        Vec2 r1 = obj1.getPosition();
        Vec2 r2 = obj2.getPosition();
        Vec2 &v1 = obj1.m_vel;
        Vec2 &v2 = obj2.m_vel;
        float &w1 = shape1.angle_vel;
        float &w2 = shape2.angle_vel;
        float I1 = shape1.moment_of_inertia;
        float I2 = shape2.moment_of_inertia;
        float m1 = shape1.mass;
        float m2 = shape2.mass;

        Vec2 connection_point_world1 = utils::rotate(joint.connection_point1, obj1.getAngle());
        connection_point_world1 = {connection_point_world1.x * obj1.getSize().x / 2.f, connection_point_world1.y * obj1.getSize().y / 2.f};
        Vec2 connection_point_world2 = utils::rotate(joint.connection_point2, obj2.getAngle());
        connection_point_world2 = {connection_point_world2.x * obj2.getSize().x / 2.f, connection_point_world2.y * obj2.getSize().y / 2.f};
        Vec2 contact_point1 = connection_point_world1 + r1;
        Vec2 contact_point2 = connection_point_world2 + r2;
        Vec2 dr = contact_point2 - contact_point1;
        float contact_distance = utils::norm(dr);
        dr /= contact_distance;

        Vec2 orient1 = utils::angle2dir(obj1.getAngle());
        Vec2 n1 = perp(orient1);
        float n1_dr = utils::dot(n1, dr);

        float contact_angle = utils::angleBetween(orient1, dr);

        Vec2 r1_contact = contact_point1 - r1;
        Vec2 r2_contact = contact_point2 - r2;

        Vec2 v_contact1 = v1 + w1 * perp(r1_contact);
        Vec2 v_contact2 = v2 + w2 * perp(r2_contact);

        float inv_mass1 = 1. / m1 + (n1_dr * n1_dr) / I1;
        float inv_mass2 = 1. / m2;
        float effective_mass_inverse = inv_mass1 + inv_mass2;

        float J_dot_V = -utils::dot(orient1, v1) + w1 * n1_dr + utils::dot(orient1, v2);
        float b = utils::dot(orient1, dr) - 1;
        float lambda = -(J_dot_V + b / dt * 0.3) / effective_mass_inverse;

        float old_normal_impulse_sum = joint.orient_impulse_sum;
        joint.orient_impulse_sum += lambda;
        // joint.impulse_sum = std::max(0.f, joint.impulse_sum);
        float impulse = joint.orient_impulse_sum - old_normal_impulse_sum;

        v1 = v1 - impulse * orient1 / m1;
        w1 = w1 - impulse * n1_dr / I1;
        v2 = v2 + impulse * orient1 / m2;
        w2 = w2;
    }
    void CollisionSystem::resolveCollisionsPhysics(EntityArray &entities,
                                                   std::vector<CollisionManifold> &manifolds,
                                                   float dt)
    {
        for (auto &manifold : manifolds)
        {
            manifold.normal_impulse_sum.fill(0);
            manifold.tangent_impulse_sum.fill(0);
        }
        for (auto &joint : m_welds.data)
        {
            joint.impulse_sum = 0.f;
            joint.orient_impulse_sum = 0.f;
            joint.angle_impulse_sum = 0.f;
        }
        constexpr int CONTACT_RESOLUTION_ITER_COUNT = 1;

        for (int iter = 0; iter < CONTACT_RESOLUTION_ITER_COUNT; ++iter)
        {
            for (auto &manifold : manifolds)
            {
                int ent_id1 = manifold.ref_entity;
                int ent_id2 = manifold.inc_entity;
                Entity &ent1 = entities.at(ent_id1);
                Entity &ent2 = entities.at(ent_id2);
                PhysicsComponent &p1 = m_components_physics.get(ent_id1);
                PhysicsComponent &p2 = m_components_physics.get(ent_id2);

                for (int contact_point_id = 0; contact_point_id < manifold.point_count; ++contact_point_id)
                {
                    resolveContactPointNormal(manifold.points[contact_point_id].point,
                                              manifold.normal_impulse_sum[contact_point_id],
                                              manifold.reference_edge_normal,
                                              ent1, ent2,
                                              p1, p2,
                                              0.6f,
                                              -0.2 / dt * manifold.points[contact_point_id].penetration);
                }
            }

            std::vector<int> to_remove_welds;
            for (std::size_t weld_id = 0; weld_id < m_welds.data.size(); ++weld_id)
            {
                auto &weld = m_welds.data.at(weld_id);
                int ent_id1 = weld.ent_id1;
                int ent_id2 = weld.ent_id2;

                Entity &ent1 = entities.at(ent_id1);
                Entity &ent2 = entities.at(ent_id2);
                PhysicsComponent &p1 = m_components_physics.get(ent_id1);
                PhysicsComponent &p2 = m_components_physics.get(ent_id2);
                resolveWeld(weld, ent1, ent2, p1, p2, dt);
            }

            for (int weld_id : to_remove_welds)
            {
                m_welds.erase(weld_id);
            }
        }
        //! integrate angular velocities
        std::size_t comp_count = m_components_physics.size();
        const auto &ent_ids = m_components_physics.data_ind2id;
        const auto &comps = m_components_physics.data;
        for (std::size_t comp_id = 0; comp_id < comp_count; ++comp_id)
        {
            Entity &entity = entities.at(ent_ids[comp_id]);
            entity.orient = utils::rotate(entity.orient, comps.at(comp_id).angle_vel * dt);
        }
    }

    void CollisionSystem::postUpdate(float dt, EntityArray &entities)
    {
        resolveCollisionsPhysics(entities, m_manifolds, dt);

        for (DoubleJoint &weld : m_welds_to_add)
        {
            m_welds.insert(weld.ent_id2, weld);
        }
        m_welds_to_add.clear();
    }

    void bounceFromSecond(GameObject &obj1, GameObject &obj2, const CollisionData &c_data)
    {
        Vec2 mvt = c_data.separation_axis;
        float collision_vel = utils::dot(mvt, obj1.getVel() - obj2.getVel());
        if (collision_vel > 0.f)
        {
            obj1.setPosition(obj1.getPosition() - mvt * c_data.minimum_translation);
            obj1.m_vel -= 2. * mvt * collision_vel;
        }
    }

    void CollisionSystem::applyOffset(utils::Vector2f offset)
    {
        for (auto &tree : m_resolver_trees)
        {
            tree.applyOffset(offset);
        }
        m_collision_tree.applyOffset(offset);

        for (CollisionComponent &c_comp : m_components.data)
        {
            c_comp.shape.setPosition(c_comp.shape.getPosition() + offset);
        }
    }

} //! namespace collisions
