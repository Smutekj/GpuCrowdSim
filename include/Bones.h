#pragma once

#include <queue>

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/mat3x3.hpp>
#include <glm/gtx/matrix_transform_2d.hpp>

#include "Utils/Vector2.h"
#include "Color.h"

#include "Utils/ArrayOfLists.h"

namespace bones
{
    using BoneNodeId = uint32_t;
    static inline constexpr BoneNodeId NULL_BONE = std::numeric_limits<BoneNodeId>::max();

    struct AnimationBone
    {
        glm::mat3 getMatrix() const;

        struct Data
        {
            Vec2 center = {0.f};
            Vec2 scale = {1.f, 1.f};
            float rotation = 0.f;
            Color color = {1, 1, 1, 1};
            float value1 = 0.f;
            float value2 = 0.f;
        } data;

        Vec2 pivot = {0.f};

        uint32_t skeleton_id;
        uint16_t local_bone_id; //! identifies bone within the skeleton (will be replaced by order in the list)

        BoneNodeId parent = NULL_BONE;
        BoneNodeId next = NULL_BONE;
    };
    BoneNodeId insertAnimationBone(AnimationBone data, BoneNodeId parent_id = NULL_BONE);
    bool eraseAnimationBone(BoneNodeId id);

    struct AnimationBoneWorld
    {
        glm::mat3 world;

        uint32_t skeleton_id;

        BoneNodeId parent = NULL_BONE;
        BoneNodeId next = NULL_BONE;
    };

    using KeyFrameId = uint32_t;
    constexpr KeyFrameId MAX_KEYFRAME_COUNT = 1000;
    constexpr KeyFrameId NULL_KEYFRAME = MAX_KEYFRAME_COUNT + 1;
    struct KeyFrame
    {
        AnimationBone::Data anim_data;

        float duration;
        float time;
    };

    struct SkeletonAnimation
    {
        std::vector<std::vector<KeyFrame>> bone_frames;
        bool cyclic = true;
        float duration;

        AnimationBone::Data interpolate(AnimationBone::Data &current_state,
                                        BoneNodeId local_id,
                                        float t,
                                        float dt) const;
    };

    struct Skeleton
    {
        BoneNodeId bone_root_id = NULL_BONE;
        uint32_t bone_count = 0;

        uint32_t animation_id;

        float time = 0.f;

        glm::mat3 world;
    };

    constexpr BoneNodeId MAX_BONE_NODES_COUNT = 10000;
    using BoneList = std::array<AnimationBone, MAX_BONE_NODES_COUNT + 1>;
    using BoneListWorld = std::array<AnimationBoneWorld, MAX_BONE_NODES_COUNT + 1>;
    extern BoneList g_animation_bones;
    extern BoneListWorld g_animation_bones_world;
    extern BoneNodeId g_animations_bones_listhead_id;

    using SkeletonId = uint32_t;
    constexpr SkeletonId MAX_SKELETON_COUNT = 10000;
    constexpr SkeletonId NULL_SKELETON = MAX_SKELETON_COUNT + 1;
    using SkeletonList = utils::ArrayList<Skeleton, SkeletonId, MAX_SKELETON_COUNT>;
    extern SkeletonList g_skeletons;

    using AnimationId = uint16_t;
    extern std::array<SkeletonAnimation, 10> g_animations;

    struct SkeletonDefinition
    {
        BoneNodeId root_id = NULL_BONE;
        utils::ArrayList<AnimationBone, BoneNodeId, 20> bones;
        utils::ArrayList<std::vector<BoneNodeId>, BoneNodeId, 20> children;

        SkeletonDefinition()
        {
            root_id = addBone(NULL_BONE, {});
        }

        BoneNodeId addBone(BoneNodeId parent_local_bone_id, AnimationBone new_bone)
        {
            new_bone.parent = parent_local_bone_id;

            BoneNodeId new_id = bones.insert(new_bone);
            BoneNodeId test_id = children.insert({});
            assert(new_id == test_id);
            new_bone.local_bone_id = new_id;

            //! add myself to parents children list
            children.at(parent_local_bone_id).push_back(new_id);
        }
        bool removeBone(BoneNodeId local_bone_id)
        {
            if (!bones.contains(local_bone_id))
            {
                return false;
            }
            assert(children.contains(local_bone_id));
            assert(local_bone_id != root_id);

            //! children inherit new parent
            BoneNodeId parent_id = bones.at(local_bone_id).parent;
            std::vector<BoneNodeId> &removed_children = children.at(local_bone_id);
            for (BoneNodeId child_id : removed_children)
            {
                bones.at(child_id).parent = parent_id;
            }
            //! remove parents child
            std::vector<BoneNodeId> &parents_children = children.at(parent_id);
            parents_children.erase(std::remove(begin(parents_children), end(parents_children), 8), end(parents_children));

            bones.erase(local_bone_id);
            children.erase(local_bone_id);

            return true;
        }
    };
    extern utils::ArrayList<SkeletonDefinition, SkeletonId, 50> g_skeleton_definitions;

    //! \brief do not forget to initialize world transform of the skeleton!!!
    SkeletonId insertSkeleton(SkeletonId definition_id,
                              AnimationId animation_id,
                              glm::mat3 world)
    {
        const SkeletonDefinition &definition = g_skeleton_definitions.at(definition_id);

        Skeleton s;
        s.animation_id = animation_id;
        s.bone_count = definition.bones.size();
        s.world = world;
        assert(g_animations.at(animation_id).bone_frames.size() == s.bone_count);
        SkeletonId new_id = g_skeletons.insert(s);

        //! insert actual bones by going from root down
        struct BoneTreeWalker
        {
            BoneNodeId local_curr_id;
            BoneNodeId global_parent_id = NULL_BONE
        };
        std::deque<BoneTreeWalker> to_visit = {{definition.root_id, NULL_BONE}};
        while (!to_visit.empty())
        {
            auto [local_curr_id, global_parent_id] = to_visit.front();
            to_visit.pop_front();

            //! insert new bone
            AnimationBone new_bone = definition.bones.at(local_curr_id);
            new_bone.skeleton_id = new_id;
            new_bone.local_bone_id = local_curr_id;
            BoneNodeId new_global_bone_id = insertAnimationBone(new_bone, global_parent_id);

            //! initialize world transform
            if (global_parent_id != NULL_BONE)
            {
                g_animation_bones_world.at(new_global_bone_id).world = g_animation_bones_world.at(global_parent_id).world * new_bone.getMatrix();
            }
            else
            {
                g_animation_bones_world.at(new_global_bone_id).world = world * new_bone.getMatrix();
            }

            std::vector<BoneNodeId> children_local_ids = definition.children.at(local_curr_id);
            for (BoneNodeId child_local_id : children_local_ids)
            {
                to_visit.push_back({child_local_id, new_global_bone_id});
            }
        }

        return new_id;
    }

    SkeletonId eraseSkeleton(SkeletonId skeleton_id)
    {
        //! remove
        Skeleton &removed_skeleton = g_skeletons.at(skeleton_id);
        BoneNodeId curr = removed_skeleton.bone_root_id;
        BoneNodeId last = curr;
        //! set parents to NULL
        for (int i = 0; i < removed_skeleton.bone_count; ++i)
        {
            BoneNodeId next = g_animation_bones.at(curr).next;
            assert(curr != NULL_BONE);

            g_animation_bones.at(curr).parent = NULL_BONE;
            last = curr;
            curr = next;
        }
        //! insert whole bone-list into freelist
        
    }

    void animateBones(float dt);
    void animateBones(SkeletonList &skeletons,
                      BoneList &bones,
                      BoneListWorld &bones_world,
                      const std::array<SkeletonAnimation, 10> &animations,
                      float dt);

} //! namespace bones