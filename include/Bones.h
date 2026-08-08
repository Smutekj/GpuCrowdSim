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
    using SkeletonId = uint32_t;
    using AnimationId = uint16_t;
    using KeyFrameId = uint32_t;
    static inline constexpr BoneNodeId NULL_BONE = std::numeric_limits<BoneNodeId>::max();
    constexpr BoneNodeId MAX_BONE_NODES_COUNT = 10000;

    constexpr SkeletonId MAX_SKELETON_COUNT = 10000;
    constexpr SkeletonId NULL_SKELETON = MAX_SKELETON_COUNT + 1;

    constexpr KeyFrameId MAX_KEYFRAME_COUNT = 1000;
    constexpr KeyFrameId NULL_KEYFRAME = MAX_KEYFRAME_COUNT + 1;
    constexpr KeyFrameId KEYFRAME_FREELIST_HEAD = MAX_KEYFRAME_COUNT;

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

    struct AnimationBoneWorld
    {
        glm::mat3 world;
    };

    struct KeyFrame
    {
        AnimationBone::Data anim_data;

        float duration;
        float time;

        KeyFrameId next = NULL_KEYFRAME;
    };

    struct SkeletonAnimation;
    bool containsFrame(KeyFrameId framelist_head_id,
                       KeyFrameId query_frame_id);
    KeyFrameId insertFrame(SkeletonAnimation &anim,
                           BoneNodeId local_bone_id,
                           KeyFrame frame);
    bool eraseFrame(SkeletonAnimation &anim,
                    BoneNodeId local_bone_id,
                    KeyFrameId frame_id);

    struct KeyFrameList
    {
        KeyFrameId head = NULL_KEYFRAME;
        KeyFrameId last = NULL_KEYFRAME;
        KeyFrameId count = 0;
    };
    struct SkeletonAnimation
    {
        SkeletonAnimation(const char *name = "Default Animation")
            : name(name)
        {
        }

        AnimationBone::Data interpolate(const AnimationBone::Data &current_state,
                                        BoneNodeId local_id,
                                        float t,
                                        float dt) const;
        KeyFrameId findPreviousFrame(BoneNodeId local_bone_id, float t) const;
        KeyFrameId findNextFrame(BoneNodeId local_bone_id, float t) const;

        std::array<KeyFrameList, 20> bone_framelist;

        bool cyclic = true;
        float duration;

        const char *name;
    };

    struct SkeletonDefinition
    {
        SkeletonDefinition();

        BoneNodeId insertBone(BoneNodeId parent_local_bone_id, AnimationBone new_bone);
        bool eraseBone(BoneNodeId local_bone_id);
        bool eraseAnimation(AnimationId anim_id);

        std::string name = "Test Name";
        //! bones
        BoneNodeId root_id = NULL_BONE;
        utils::ArrayList<AnimationBone, BoneNodeId, 20> bones;
        utils::ArrayList<std::string, BoneNodeId, 20> names;
        utils::ArrayList<std::vector<BoneNodeId>, BoneNodeId, 20> children;

        //! animations
        std::array<SkeletonAnimation, 5> animations;
    };

    struct Skeleton
    {
        BoneNodeId bone_root_id = NULL_BONE;
        uint32_t bone_count = 0;
        uint32_t animation_id;
        SkeletonId definition_id = NULL_SKELETON;
        float time = 0.f;

        glm::mat3 world;
    };

    using BoneList = std::array<AnimationBone, MAX_BONE_NODES_COUNT + 1>;
    using BoneListWorld = std::array<AnimationBoneWorld, MAX_BONE_NODES_COUNT + 1>;

    using SkeletonList = utils::ArrayList<Skeleton, SkeletonId, MAX_SKELETON_COUNT>;

    BoneNodeId insertAnimationBone(AnimationBone data, BoneNodeId parent_id = NULL_BONE);
    bool eraseAnimationBone(BoneNodeId id);
    void clearAnimationBones();

    //!=========function block=========
    //! \brief do not forget to initialize world transform of the skeleton!!!
    SkeletonId insertSkeleton(SkeletonId definition_id,
                              AnimationId animation_id,
                              glm::mat3 world);
    bool eraseSkeleton(SkeletonId skeleton_id);
    void clearSkeletons();

    void animateBones(float dt);
    void animateBones(SkeletonList &skeletons,
                      BoneList &bones,
                      BoneListWorld &bones_world,
                      float dt);
    void updateWorld();

    //!======DATA BLOCK======//
    extern BoneList g_animation_bones;
    extern BoneListWorld g_animation_bones_world;
    extern BoneNodeId g_animations_bones_listhead_id;

    extern SkeletonList g_skeletons;

    extern utils::ArrayList<SkeletonDefinition, SkeletonId, 50> g_skeleton_definitions;

    extern std::array<KeyFrame, MAX_KEYFRAME_COUNT + 2> g_keyframes;

} //! namespace bones