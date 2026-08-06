#pragma once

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

        BoneNodeId bone_id;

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

    void animateBones(float dt);

    constexpr BoneNodeId MAX_BONE_NODES_COUNT = 10000;
    using BoneList = std::array<AnimationBone, MAX_BONE_NODES_COUNT + 1>;
    using BoneListWorld = std::array<AnimationBoneWorld, MAX_BONE_NODES_COUNT + 1>;
    extern BoneList g_animation_bones;
    extern BoneListWorld g_animation_bones_world;
    extern BoneNodeId g_animations_bones_listhead_id;

    using SkeletonId = uint32_t;
    constexpr SkeletonId MAX_SKELETON_COUNT = 10000;
    constexpr SkeletonId NULL_SKELETON = MAX_SKELETON_COUNT + 1;
    extern utils::ArrayList<Skeleton, SkeletonId, MAX_SKELETON_COUNT> g_skeletons;

    extern std::array<SkeletonAnimation, 10> g_animations;

} //! namespace bones