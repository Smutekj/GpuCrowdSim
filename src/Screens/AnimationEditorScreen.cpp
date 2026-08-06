
#include "AnimationEditorScreen.h"

#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl2.h>
#include <imgui_stdlib.h>

#include "boost/describe.hpp"

#include "nlohmann/json.hpp"

#include "BlurredRect.h"
#include "serializers.h"

namespace bones
{
    BOOST_DESCRIBE_STRUCT(bones::AnimationBone::Data, (), (center, scale, rotation, color, value1, value2));
    BOOST_DESCRIBE_STRUCT(bones::KeyFrame, (), (anim_data, time));
}
using namespace bones;

static nlohmann::json s_animation_data; //! contains all animations

nlohmann::json exportAnimation(const bones::SkeletonAnimation &animation)
{
    nlohmann::json data;
    for (int local_bone_id = 0; local_bone_id < animation.bone_frames.size(); ++local_bone_id)
    {
        const std::vector<KeyFrame> &frames = animation.bone_frames.at(local_bone_id);
        nlohmann::json bone_frames_data;

        for (const KeyFrame &frame : frames)
        {
            bone_frames_data.push_back(serialize(frame));
        }

        data["bone_frames"].push_back(bone_frames_data);
    }
    data["cyclic"] = animation.cyclic;
    data["duration"] = animation.duration;

    return data;
}

SkeletonAnimation importAnimation(const nlohmann::json &animation_data)
{
    SkeletonAnimation anim;
    anim.bone_frames.resize(animation_data.at("frames").size());

    for (auto &frames : anim.bone_frames)
    {
        auto frames_data = animation_data["bone_frames"];

        for (auto frame_data : frames_data)
        {
            frames.push_back(deserialize<KeyFrame>(frame_data));
        }
    }
    anim.cyclic = animation_data.value("cyclic", true);
    anim.duration = animation_data.at("duration");

    return anim;
}


AnimationEditorScreen::AnimationEditorScreen(Renderer &window,
                                             Assets &assets,
                                             PostOffice &messenger)
    : m_messenger(messenger),
      m_assets(assets),
      m_window(window)
{
    auto win_size = m_window.getTargetSize();
    std::filesystem::path shaders_directory = std::string{RESOURCES_DIR} + "Shaders/";
    m_layers.addLayer("Window", 2, {}, win_size.y, win_size.x);
    m_layers.getCanvas("Window").setShadersPath(shaders_directory);
    m_layers.getCanvas("Window").registerDrawable<BlurredRect>();
    m_layers.getCanvas("Window").addShader("roundedRect", "blurredRect.vert", "roundedRect.frag");
    m_layers.getCanvas("Window").addShader("skewedRoundedRect", "blurredRect.vert", "skewedRoundedRect.frag");

    makeUI();
}

void AnimationEditorScreen::handleEvent(const SDL_Event &event)
{
    auto mouse_pos = m_window.getMouseInWorld();
}
void AnimationEditorScreen::update(float dt)
{
    m_scheduler.update(dt);

    if (m_animation_running)
    {
        bones::animateBones(dt);
    }
}

void AnimationEditorScreen::draw(Renderer &window)
{
    window.m_view = window.getDefaultView();
    auto win_size = window.getTargetSize();

    //! draw transparent background;
    // RectangleSimple background({0.0, 0.0, 0.0, 0.9});
    // Sprite background = m_assets.atlases.getSprite("Space2");
    // background.setPosition(win_size / 2.f);
    // background.m_tex_rect.height = background.m_tex_rect.width * m_window.getTarget().getAspect();
    // background.setScale(win_size);
    // window.drawSprite(background);
    // window.drawAll();

    m_layers.clearAllLayers();
    m_layers.setView(window.m_view);
    m_layers.drawInto(window);

    window.drawAll();
};

void AnimationEditorScreen::makeUI()
{
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL2_NewFrame();
    ImGui::NewFrame();

    struct UIWindowState
    {
        const char *name;
        bool is_open = false;
        ImVec2 position;
        ImVec2 size;
        void (*draw)(AnimationEditorScreen &) = nullptr;
    };
    static std::array<UIWindowState, 2> s_windows = {
        UIWindowState{
            .name = "Lights",
        },
        UIWindowState{
            .name = "Combat",
        },
    };

    Vec2 window_size = m_window.getTargetSize();
    constexpr int NAV_BAR_HEIGHT = 20;
    ImVec2 window_pos = {0, 0};
    ImGui::SetNextWindowPos(window_pos);
    // ImGui::SetNextWindowSize({window_size.x, NAV_BAR_HEIGHT});
    if (ImGui::Begin("TopNavBar", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoTitleBar))
    {
        for (UIWindowState &window_state : s_windows)
        {
            if (ImGui::Button(window_state.name, ImVec2{window_size.x / s_windows.size(), NAV_BAR_HEIGHT}))
            {
                window_state.is_open = !window_state.is_open;
            }
            ImGui::SameLine();
        }
        if (ImGui::Button("Play"))
        {
            m_animation_running = !m_animation_running;
        }
    }
    int height = ImGui::GetWindowHeight();
    ImGui::End();
    window_pos.y = height;

    for (UIWindowState &window_state : s_windows)
    {

        if (window_state.is_open && window_state.draw)
        {
            ImGui::SetNextWindowPos(window_pos);
            if (ImGui::Begin((std::string{window_state.name} + "##0").c_str(), &window_state.is_open))
            {
                window_state.draw(*this);
            }
            int height = ImGui::GetWindowSize().y;
            ImGui::End();

            window_pos.y += height;
        }
    }

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void AnimationEditorScreen::drawAnimatedBones(Renderer &canvas, Assets &assets)
{
    if (m_selected_skeleton_id == NULL_SKELETON)
    {
        return;
    }

    const Skeleton &selected_skeleton = m_skeletons.at(m_selected_skeleton_id);
    bones::BoneNodeId curr = selected_skeleton.bone_root_id;
    bones::BoneNodeId count = selected_skeleton.bone_count;
    for (int i = 0; i < count; ++count)
    {
        const AnimationBone &bone = g_animation_bones.at(curr);
        const AnimationBoneWorld &bone_world = g_animation_bones_world.at(curr);
        curr = bone.next;

        glm::mat3 m = bone_world.world;
        BlurredRect rect;
        rect.angle = std::atan2(m[1][0], m[0][0]);
        rect.pos = {m[2][0], m[2][1]};
        rect.scale = {glm::length(glm::vec2(m[0][0], m[0][1])),
                      glm::length(glm::vec2(m[1][0], m[1][1]))};
        rect.corner_radius = 0.2;
        rect.fill_color = bone.data.color;
        canvas.drawBatched(rect, "roundedRect");
    }
}

void AnimationEditorScreen::activate()
{
}
