#pragma once

#include "BVH.h"

#include <vector>
#include <unordered_set>

#include "GameObject.h"
#include "Collisions.h"

#include "PostOffice.h"
#include "Systems/System.h"
#include "Renderer.h"

#include "ObjectRegistry.h"
#include "Collisions/CollisionComponent.h"

struct PhysicsComponent
{
    float mass = 1.f;
    float moment_of_inertia = 1.f;
    float angle_vel = 0.f;
    Vec2 vel;
};
struct RayCastResult
{
    int entity_id = -1;
    float distance;
    utils::Vector2f hit;
};
struct DoubleJoint
{
    float angle = 0;
    float length;
    utils::Vector2f connection_point1 = {0, 0};
    utils::Vector2f connection_point2 = {0, 0};
    int ent_id1;
    int ent_id2;
    float impulse_sum = 0.f;
    float orient_impulse_sum = 0.f;
    float angle_impulse_sum = 0.f;
};

namespace collisions
{
    struct pair_hash
    {
        inline std::size_t operator()(const std::pair<int, int> &v) const
        {
            return (((std::size_t)v.first) << 16) + (unsigned long)v.second;
        }
    };

    using CollisionCallbackT = std::function<void(Entity&, Entity&, CollisionData)>;
    class CollisionSystem : public SystemI
    {

    public:
        CollisionSystem(PostOffice &m_messenger, utils::ContiguousColony<CollisionComponent, int> &comps, utils::ContiguousColony<PhysicsComponent, int> &p_comps);

        void insertObject(GameObject &object);
        void removeObject(GameObject &object);

        void preUpdate(float dt, EntityArray &entities) override;
        void preUpdateMulti(float dt, EntityArray &entities);
        void preUpdateSingle(float dt, EntityArray &entities);
        void update(float dt) override {}
        void postUpdate(float dt, EntityArray &entities) override;
        
        void applyOffset(utils::Vector2f offset);

        void draw(Renderer &canvas, EntityArray &entities);

        void registerResolver(ResolverType type_a, ResolverType type_b, CollisionCallbackT callback = nullptr);

        std::vector<CollisionComponent *> findIntersections(std::vector<ResolverType> types, ConvexPolygon collision_body);
        std::vector<int> findIntersectionsEntities(std::vector<ResolverType> types, ConvexPolygon collision_body);
        RayCastResult findClosestIntesection(ResolverType type,
                                                   utils::Vector2f at,
                                                   utils::Vector2f dir,
                                                   float max_distance,
                                                   std::function<bool(CollisionComponent&, int)> filter = nullptr);

    private:
        void narrowPhase(const std::vector<std::pair<int, int>> &colliding_pairs,
                         EntityArray &entities,
                         CollisionCallbackT &callback);

        void resolveCollisionsPhysics(EntityArray &entities, std::vector<CollisionManifold> &manifolds, float dt);

    public:
        utils::ContiguousColony<DoubleJoint, int> m_welds;
        std::deque<DoubleJoint> m_welds_to_add;

    private:
        PostOffice *p_post_office;
        std::unordered_map<std::pair<int, int>, CollisionCallbackT, pair_hash> m_registered_resolvers;

        utils::ContiguousColony<CollisionComponent, int> &m_components;
        utils::ContiguousColony<PhysicsComponent, int> &m_components_physics;
        std::vector<CollisionManifold> m_manifolds;

        std::unordered_map<int, std::weak_ptr<GameObject>> m_objects;
        // std::unordered_map<ObjectType, BoundingVolumeTree> m_object_type2tree;

        struct Resolver
        {
            ResolverType type1;
            ResolverType type2;
            CollisionCallbackT callback;
        };
        std::vector<Resolver> m_resolvers;
        std::array<BoundingVolumeTree, (int)ResolverType::Count> m_resolver_trees;

        BoundingVolumeTree m_collision_tree;
    };
    
    void bounceFromSecond(GameObject &obj1, GameObject &obj2, const CollisionData& c_data);

} //! namespace collisions
