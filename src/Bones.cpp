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

    utils::ArrayList<SkeletonDefinition, SkeletonId, 50> g_skeleton_definitions;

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
            BoneNodeId global_parent_id = NULL_BONE;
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

    bool eraseSkeleton(SkeletonId skeleton_id)
    {
        //! remove
        if (!g_skeletons.contains(skeleton_id))
        {
            return false;
        }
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
        g_animation_bones.at(last).next = g_animation_bones.at(FREELIST_BONE_ID).next;
        g_animation_bones.at(FREELIST_BONE_ID).next = removed_skeleton.bone_root_id;

        return true;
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

        return bones::interpolate(current_state,
                                  target_frame_it->anim_data,
                                  dt / (target_frame_it->time - t));
    }

    void animateBones(float dt)
    {
        animateBones(g_skeletons, g_animation_bones, g_animation_bones_world, g_animations, dt);
    }

    void animateBones(SkeletonList &skeletons,
                      BoneList &bones,
                      BoneListWorld &bones_world,
                      const std::array<SkeletonAnimation, 10> &animations,
                      float dt)
    {
        skeletons.forEach([dt](Skeleton &skeleton)
                          { skeleton.time += dt; });
        //! update local transforms using keyframes
        BoneNodeId curr = g_animations_bones_listhead_id;
        while (curr != NULL_BONE)
        {
            AnimationBone &bone = bones.at(curr);
            curr = bone.next;

            const Skeleton &skeleton = skeletons.at(bone.skeleton_id);
            const SkeletonAnimation &anim = animations.at(skeleton.animation_id);

            bone.data = anim.interpolate(bone.data, bone.local_bone_id, skeleton.time, dt);
        }

        //! calculate new global transforms from parent global + new local
        curr = g_animations_bones_listhead_id;
        while (curr != NULL_BONE)
        {
            AnimationBone &bone = bones.at(curr);
            glm::mat3 &bone_world = bones_world.at(curr).world;
            curr = bone.next;
            if (bone.parent != NULL_BONE)
            {
                const glm::mat3 &parent_bone_world = bones_world.at(bone.parent).world;
                bone_world = parent_bone_world * bone.getMatrix();
            }
            else
            {
                bone_world = skeletons.at(bone.skeleton_id).world * bone.getMatrix();
            }
        }
    }

} //! namespace bones