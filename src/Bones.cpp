#include "Bones.h"

namespace bones
{

    constexpr BoneNodeId FREELIST_BONE_ID = 0;

    BoneList g_animation_bones;
    BoneListWorld g_animation_bones_world;
    BoneNodeId g_animations_bones_listhead_id = NULL_BONE;
    BoneNodeId g_animation_bones_max_count = 0;

    std::array<SkeletonAnimation, 10> g_animations;

    SkeletonId g_skeleton_head_id = NULL_SKELETON;
    SkeletonId g_skeleton_max_count = NULL_SKELETON;
    utils::ArrayList<Skeleton, uint32_t, MAX_SKELETON_COUNT> g_skeletons;

    glm::mat3 AnimationBone::getMatrix() const
    {
        auto mat = glm::mat3(1);
        mat = glm::translate(mat, glm::vec2(data.center.x, data.center.y));
        mat = glm::rotate(mat, data.rotation);
        mat = glm::scale(mat, glm::vec2(data.scale.x, data.scale.y));
        return mat;
    }

    static void returnToFreelist(BoneNodeId id)
    {
        g_animation_bones.at(id).parent = NULL_BONE;

        g_animation_bones.at(id).next = g_animation_bones.at(FREELIST_BONE_ID).next;
        g_animation_bones.at(FREELIST_BONE_ID).next = id;
    }

    static BoneNodeId takeFromFreelist()
    {
        if (g_animation_bones.at(FREELIST_BONE_ID).next == NULL_BONE)
        {
            g_animation_bones_max_count++;
            return g_animation_bones_max_count;
        }
        BoneNodeId new_id = g_animation_bones.at(FREELIST_BONE_ID).next;
        g_animation_bones.at(FREELIST_BONE_ID).next = g_animation_bones.at(new_id).next;
        return new_id;
    }

    BoneNodeId insertAnimationBone(AnimationBone data, BoneNodeId parent_id)
    {
        BoneNodeId new_id = takeFromFreelist();

        AnimationBone &new_node = g_animation_bones.at(new_id);
        new_node = data;

        new_node.next = g_animations_bones_listhead_id;
        g_animations_bones_listhead_id = new_id;

        new_node.parent = parent_id;

        return new_id;
    }

    bool eraseAnimationBone(BoneNodeId id)
    {
        return false;
    }

    template <class T>
    static T lerp(const T &d1, const T &d2, float t)
    {
        return (1.f - t) * d1 + t * d2;
    }

    static AnimationBone::Data interpolate(const AnimationBone::Data &d1,
                                           const AnimationBone::Data &d2,
                                           float x)
    {
        return AnimationBone::Data{
            .center = lerp(d1.center, d2.center, x),
            .scale = lerp(d1.scale, d2.scale, x),
            .rotation = lerp(d1.rotation, d2.rotation, x),
            .color = lerp(d1.color, d2.color, x),
            .value1 = lerp(d1.value1, d2.value2, x),
            .value2 = lerp(d1.value2, d2.value2, x),
        };
    }

    AnimationBone::Data SkeletonAnimation::interpolate(AnimationBone::Data &current_state,
                                                       BoneNodeId local_id,
                                                       float t,
                                                       float dt) const
    {
        if (bone_frames.at(local_id).empty())
        {
            return current_state;
        }

        if (!cyclic && t > duration)
        {
            return current_state;
        }

        t = t - duration * std::floor(t / duration);

        const std::vector<KeyFrame> &frames = bone_frames.at(local_id);
        auto target_frame_it = std::find_if(begin(frames), end(frames), [t](const KeyFrame &frame)
                                            { return frame.time > t; });
        if (target_frame_it == end(frames))
        {
            target_frame_it = begin(frames);
        }

        return bones::interpolate(current_state, target_frame_it->anim_data, dt / (target_frame_it->time - t));
    }

    void animateBones(float dt)
    {
        g_skeletons.forEach([dt](Skeleton &skeleton)
                            { skeleton.time += dt; });
        //! update local transforms using keyframes
        BoneNodeId curr = g_animations_bones_listhead_id;
        while (curr != NULL_BONE)
        {
            AnimationBone &bone = g_animation_bones.at(curr);
            curr = bone.next;

            const Skeleton &skeleton = g_skeletons.at(bone.skeleton_id);
            const SkeletonAnimation &anim = g_animations.at(skeleton.animation_id);

            bone.data = anim.interpolate(bone.data, bone.local_bone_id, skeleton.time, dt);
        }

        //! calculate new global transforms from parent global + new local
        curr = g_animations_bones_listhead_id;
        while (curr != NULL_BONE)
        {
            AnimationBone &bone = g_animation_bones.at(curr);
            glm::mat3 &bone_world = g_animation_bones_world.at(curr).world;
            curr = bone.next;
            if (bone.parent != NULL_BONE)
            {
                const glm::mat3 &parent_bone_world = g_animation_bones_world.at(bone.parent).world;
                bone_world = parent_bone_world * bone.getMatrix();
            }
            else
            {
                bone_world = g_skeletons.at(bone.skeleton_id).world * bone.getMatrix();
            }
        }
    }

} //! namespace bones