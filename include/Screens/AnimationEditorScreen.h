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

    enum class Action
    {
        Translation,
        Rotation,        
        Scale,        
        PivotChange,        
        Selection,
    };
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
    
    void handleMouseUpEvent(const SDL_MouseButtonEvent& mouse);
    void handleMouseDownEvent(const SDL_MouseButtonEvent& mouse);
    void handleMouseMotion(const SDL_MouseMotionEvent& motion);
    void handleKeyDownEvent(const SDL_KeyboardEvent& key);
    void handleKeyUpEvent(const SDL_KeyboardEvent& key);

private:
    PostOffice &m_messenger;
    Assets &m_assets;
    Renderer &m_window;
    LayersHolder m_layers;

    Scheduler m_scheduler;

    Action m_action = Action::Selection;

    float m_animation_speed = 1.f;
    bool m_animation_running = false;
    std::filesystem::path m_animation_filename;

    bool m_left_button_held = false;

    std::string m_new_skeleton_name = "New Skeleton";
    bones::SkeletonId m_selected_skeleton_def_id = bones::NULL_SKELETON;
    bones::BoneNodeId m_selected_local_bone_id = bones::NULL_BONE;
    bones::BoneNodeId m_selected_local_bone_parent_id = bones::NULL_BONE;

    bones::SkeletonId m_drawn_skeleton_id = bones::NULL_SKELETON;
    
    Vec2 m_start_click_world_pos;
    Vec2 m_click_world_offset;
    
};
