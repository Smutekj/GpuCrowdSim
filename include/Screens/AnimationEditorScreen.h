#pragma once

#include "Screen.h"
#include "DrawLayer.h"
#include "Assets.h"
#include "Utils/Scheduler.h"
#include "PostOffice.h"
#include "Layout.h"
#include "UIElements.h"
#include "Bones.h"

class AnimationEditorScreen : public Screen
{
public:
    AnimationEditorScreen(Renderer &window,
                          Assets &assets,
                          PostOffice &messenger);

    void handleEvent(const SDL_Event &event) final;
    void update(float dt) final;
    void draw(Renderer &window) final;
    void activate() override;

private:
    void drawAnimatedBones(Renderer &canvas, Assets &assets);
    void makeUI();

private:
    PostOffice &m_messenger;
    Assets &m_assets;
    Renderer &m_window;
    LayersHolder m_layers;

    Scheduler m_scheduler;

    float m_animation_speed = 1.f;
    bool m_animation_running = true;
    std::filesystem::path m_animation_filename;
    

    std::string m_new_skeleton_name = "New Skeleton";
    bones::SkeletonId m_selected_skeleton_id = bones::NULL_SKELETON;
    bones::BoneNodeId m_selected_local_bone_id = bones::NULL_BONE;
    bones::BoneNodeId m_selected_local_bone_parent_id = bones::NULL_BONE;

    bones::SkeletonList m_skeletons;
    std::array<bones::SkeletonAnimation, 10> m_animations;
    bones::BoneList m_bones;
    bones::BoneListWorld m_bones_world;
};
