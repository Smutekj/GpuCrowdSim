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

    KeyFrameId g_keyframe_max_count = 0;
    std::array<KeyFrame, MAX_KEYFRAME_COUNT + 2> g_keyframes;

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
    SkeletonDefinition::SkeletonDefinition()
    {
        root_id = insertBone(NULL_BONE, {});
    }

    BoneNodeId SkeletonDefinition::insertBone(BoneNodeId parent_local_bone_id, AnimationBone new_bone)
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
    bool SkeletonDefinition::eraseBone(BoneNodeId local_bone_id)
    {
        if (!bones.contains(local_bone_id))
        {
            return false;
        }
        assert(children.contains(local_bone_id));
        assert(local_bone_id != root_id);

        //! children inherit new parent
        BoneNodeId parent_id = bones.at(local_bone_id).parent;
        std::vector<BoneNodeId> &parents_children = children.at(parent_id);
        std::vector<BoneNodeId> &removed_children = children.at(local_bone_id);
        for (BoneNodeId child_id : removed_children)
        {
            bones.at(child_id).parent = parent_id;
            parents_children.push_back(child_id);
        }
        //! remove parents child
        parents_children.erase(std::remove(begin(parents_children), end(parents_children), local_bone_id), end(parents_children));

        //! erase all it's keyframes?
        for (auto &anim : animations)
        {
            KeyFrameId frame_id = anim.bone_framelist.at(local_bone_id).head;
            while (frame_id != NULL_KEYFRAME)
            {
                eraseFrame(anim, local_bone_id, frame_id);
                frame_id = g_keyframes.at(frame_id).next;
            }
            anim.bone_framelist.at(local_bone_id) = {};
        }

        bones.erase(local_bone_id);
        children.erase(local_bone_id);
        names.erase(local_bone_id);
        
        return true;
    }

    SkeletonId insertSkeleton(SkeletonId definition_id,
                              AnimationId animation_id,
                              glm::mat3 world)
    {
        const SkeletonDefinition &definition = g_skeleton_definitions.at(definition_id);

        Skeleton s;
        s.animation_id = animation_id;
        s.definition_id = definition_id;
        s.bone_count = definition.bones.size();
        s.world = world;
        SkeletonId new_id = g_skeletons.insert(s);

        //! insert actual bones by going from root down
        struct BoneTreeWalker
        {
            BoneNodeId local_curr_id;
            BoneNodeId global_parent_id = NULL_BONE;
        };

        //! insert root bone
        AnimationBone new_bone = definition.bones.at(definition.root_id);
        new_bone.skeleton_id = new_id;
        new_bone.local_bone_id = definition.root_id;
        BoneNodeId root_global_bone_id = insertAnimationBone(new_bone, NULL_BONE);
        g_animation_bones_world.at(root_global_bone_id).world = world * new_bone.getMatrix();
        g_skeletons.at(new_id).bone_root_id = root_global_bone_id;

        BoneNodeId prev_global_bone_id = root_global_bone_id;
        std::deque<BoneTreeWalker> to_visit;
        std::vector<BoneNodeId> children_local_ids = definition.children.at(definition.root_id);
        for (BoneNodeId child_local_id : children_local_ids)
        {
            to_visit.push_back({child_local_id, root_global_bone_id});
        }
        while (!to_visit.empty())
        {
            auto [local_curr_id, global_parent_id] = to_visit.front();
            to_visit.pop_front();

            //! insert new bone
            AnimationBone new_bone = definition.bones.at(local_curr_id);
            new_bone.skeleton_id = new_id;
            new_bone.local_bone_id = local_curr_id;
            BoneNodeId new_global_bone_id = insertAnimationBone(new_bone, global_parent_id);

            //! ensure next pointers go from root to children
            g_animation_bones.at(prev_global_bone_id).next = new_global_bone_id;
            prev_global_bone_id = new_global_bone_id;

            //! initialize world transform
            if (global_parent_id != NULL_BONE)
            {
                g_animation_bones_world.at(new_global_bone_id).world = g_animation_bones_world.at(global_parent_id).world * new_bone.getMatrix();
            }

            std::vector<BoneNodeId> children_local_ids = definition.children.at(local_curr_id);
            for (BoneNodeId child_local_id : children_local_ids)
            {
                to_visit.push_back({child_local_id, new_global_bone_id});
            }
        }
        g_animation_bones.at(prev_global_bone_id).next = NULL_BONE;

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

        removed_skeleton.definition_id = NULL_SKELETON;
        g_skeletons.erase(skeleton_id);

        return true;
    }

    void clearSkeletons()
    {
        g_skeletons.clear();
        clearAnimationBones();
    }

    bool eraseAnimationBone(BoneNodeId id)
    {
        assert(false);
        return false;
    }
    void clearAnimationBones()
    {

        BoneNodeId curr = g_animations_bones_listhead_id;
        BoneNodeId last = curr;
        //! set parents to null
        while (curr != NULL_BONE)
        {
            g_animation_bones.at(curr).parent = NULL_BONE;
            last = curr;
            curr = g_animation_bones.at(curr).next;
        }

        //! insert whole bone-list into freelist
        g_animation_bones.at(last).next = g_animation_bones.at(FREELIST_BONE_ID).next;
        g_animation_bones.at(FREELIST_BONE_ID).next = g_animations_bones_listhead_id;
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
    AnimationBone::Data SkeletonAnimation::interpolate(const AnimationBone::Data &current_state,
                                                       BoneNodeId local_id,
                                                       float t,
                                                       float dt) const
    {
        KeyFrameId framelist_head = bone_framelist.at(local_id).head;
        if (framelist_head == NULL_KEYFRAME)
        {
            //! this bone is not animated
            return current_state;
        }

        if (!cyclic && t > duration)
        {
            return current_state;
        }

        t = t - duration * std::floor(t / duration);

        KeyFrameId target_frame_id = findNextFrame(local_id, t);
        float target_time = g_keyframes.at(target_frame_id).time;
        if (target_frame_id == NULL_KEYFRAME)
        {
            //! we are after the last frame -> come back to the first one
            target_frame_id = framelist_head;
            target_time = duration;
        }

        const KeyFrame &target_frame = g_keyframes.at(target_frame_id);
        return bones::interpolate(current_state,
                                  target_frame.anim_data,
                                  dt / (target_time - t));
    }

    KeyFrameId SkeletonAnimation::findPreviousFrame(BoneNodeId local_bone_id, float t) const
    {
        assert(local_bone_id < bone_framelist.size());
        KeyFrameId target_frame_id = bone_framelist.at(local_bone_id).head;
        KeyFrameId prev_frame_id = NULL_KEYFRAME;
        while (target_frame_id != NULL_KEYFRAME)
        {
            const KeyFrame &frame = g_keyframes.at(target_frame_id);
            if (frame.time > t)
            {
                return prev_frame_id;
            }
            prev_frame_id=  target_frame_id;
            target_frame_id = frame.next;
        }
        return prev_frame_id;
    }
    KeyFrameId SkeletonAnimation::findNextFrame(BoneNodeId local_bone_id, float t) const
    {
        KeyFrameId target_frame_id = bone_framelist.at(local_bone_id).head;
        while (target_frame_id != NULL_KEYFRAME)
        {
            const KeyFrame &frame = g_keyframes.at(target_frame_id);
            if (frame.time > t)
            {
                return target_frame_id;
            }
            target_frame_id = frame.next;
        }
        return target_frame_id;
    }
    bool containsFrame(KeyFrameId framelist_head_id, KeyFrameId query_frame_id)
    {
        KeyFrameId curr = framelist_head_id;
        while (curr != NULL_KEYFRAME)
        {
            if (curr == query_frame_id)
            {
                return true;
            }
            curr = g_keyframes.at(curr).next;
        }

        return false;
    }

    KeyFrameId insertFrame(SkeletonAnimation &anim, BoneNodeId local_bone_id, KeyFrame frame)
    {
        //! take from freelist
        KeyFrameId new_id = g_keyframes.at(KEYFRAME_FREELIST_HEAD).next;
        if (new_id == NULL_KEYFRAME)
        {
            new_id = g_keyframe_max_count;
            assert(g_keyframe_max_count < g_keyframes.max_size());
            g_keyframe_max_count++;
        }

        g_keyframes.at(new_id) = frame;

        KeyFrameId prev_frame_id = anim.findPreviousFrame(local_bone_id, frame.time);

        if (prev_frame_id == NULL_KEYFRAME)
        {
            //! nobody is prev -> inserting at a head position
            KeyFrameId &framelist_head_id = anim.bone_framelist.at(local_bone_id).head;
            g_keyframes.at(new_id).next = g_keyframes.at(framelist_head_id).next;
            framelist_head_id = new_id;
        }
        else
        {
            g_keyframes.at(new_id).next = g_keyframes.at(prev_frame_id).next;
            g_keyframes.at(prev_frame_id).next = new_id;
        }

        KeyFrameId &framelist_last_id = anim.bone_framelist.at(local_bone_id).last;
        if (prev_frame_id == framelist_last_id)
        {
            framelist_last_id = new_id;  
        }

        anim.bone_framelist.at(local_bone_id).count++;

        return new_id;
    }
    bool eraseFrame(SkeletonAnimation &anim, BoneNodeId local_bone_id, KeyFrameId frame_id)
    {
        KeyFrameId &framelist_head = anim.bone_framelist.at(local_bone_id).head;
        KeyFrameId &framelist_last = anim.bone_framelist.at(local_bone_id).last;
        assert(framelist_head = NULL_KEYFRAME);
        if (!containsFrame(framelist_head, frame_id))
        {
            return false;
        }
        assert(anim.bone_framelist.at(local_bone_id).count >= 1);
        anim.bone_framelist.at(local_bone_id).count--;

        if (frame_id == framelist_head)
        {
            framelist_head = g_keyframes.at(frame_id).next;
            //! return to freelist
            g_keyframes.at(frame_id).next = g_keyframes.at(KEYFRAME_FREELIST_HEAD).next;
            g_keyframes.at(KEYFRAME_FREELIST_HEAD).next = frame_id;
            if (frame_id == framelist_last)
            {
                framelist_last = NULL_KEYFRAME;
            }
            return true;
        }

        //! find previous frame
        KeyFrameId curr = framelist_head;
        while (curr != NULL_KEYFRAME)
        {
            KeyFrameId next = g_keyframes.at(curr).next;
            if (next == frame_id)
            {
                break;
            }
            curr = next;
        }
        g_keyframes.at(curr).next = g_keyframes.at(frame_id).next;
        if (frame_id == framelist_last)
        {
            framelist_last = curr;
        }

        //! return to freelist
        g_keyframes.at(frame_id).next = g_keyframes.at(KEYFRAME_FREELIST_HEAD).next;
        g_keyframes.at(KEYFRAME_FREELIST_HEAD).next = frame_id;
        return true;
    }

    void animateSkeleton(Skeleton &skeleton, float dt)
    {
        //! update local transforms using keyframes
        BoneNodeId curr = skeleton.bone_root_id;
        int i = 0;
        while (curr != NULL_BONE)
        {
            AnimationBone &bone = g_animation_bones.at(curr);
            curr = bone.next;

            assert(g_skeleton_definitions.contains(skeleton.definition_id));
            const SkeletonAnimation &anim = g_skeleton_definitions.at(skeleton.definition_id).animations.at(skeleton.animation_id);

            bone.data = anim.interpolate(bone.data, bone.local_bone_id, skeleton.time, dt);
            i++;
        }
        assert(i == skeleton.bone_count);
    }
    void updateSkeletonBonesWorld(Skeleton &skeleton)
    {
        //! first update parent because his world lives inside skeleton
        BoneNodeId curr = skeleton.bone_root_id;
        g_animation_bones_world.at(curr).world = skeleton.world * g_animation_bones.at(curr).getMatrix();
        curr = g_animation_bones.at(curr).next;
        while (curr != NULL_BONE)
        {
            AnimationBone &bone = g_animation_bones.at(curr);
            glm::mat3 &bone_world = g_animation_bones_world.at(curr).world;
            curr = bone.next;

            const glm::mat3 &parent_bone_world = g_animation_bones_world.at(bone.parent).world;
            bone_world = parent_bone_world * bone.getMatrix();
        }
    }

    void animateBones(float dt)
    {
        animateBones(g_skeletons, g_animation_bones, g_animation_bones_world, dt);
    }

    void animateBones(SkeletonList &skeletons,
                      BoneList &bones,
                      BoneListWorld &bones_world,
                      float dt)
    {
        skeletons.forEach([dt](Skeleton &skeleton)
                          {
                             skeleton.time += dt;
                            animateSkeleton(skeleton, dt); });
    }

    void updateWorld()
    {

        g_skeletons.forEach([](Skeleton &skeleton)
                            { updateSkeletonBonesWorld(skeleton); });
    }

} //! namespace bones