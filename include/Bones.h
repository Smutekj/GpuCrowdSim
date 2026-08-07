#pragma once

#include <queue>
#include <string>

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
        std::string name = "Test Name";
        BoneNodeId root_id = NULL_BONE;
        utils::ArrayList<AnimationBone, BoneNodeId, 20> bones;
        utils::ArrayList<std::string, BoneNodeId, 20> names;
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
            BoneNodeId test_id2 = names.insert(std::string{"Bone##"} + std::to_string(new_id));
            assert(new_id == test_id);
            assert(new_id == test_id2);
            new_bone.local_bone_id = new_id;

            //! add myself to parents children list
            if (parent_local_bone_id != NULL_BONE)
            {
                children.at(parent_local_bone_id).push_back(new_id);
            }
            return new_id;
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
                              glm::mat3 world);
    bool eraseSkeleton(SkeletonId skeleton_id);

    void animateBones(float dt);
    void animateBones(SkeletonList &skeletons,
                      BoneList &bones,
                      BoneListWorld &bones_world,
                      const std::array<SkeletonAnimation, 10> &animations,
                      float dt);

} //! namespace bones