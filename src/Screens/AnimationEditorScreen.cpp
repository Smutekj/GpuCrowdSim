
#include "AnimationEditorScreen.h"

#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl2.h>
#include <imgui_stdlib.h>

#include "boost/describe.hpp"

#include "nlohmann/json.hpp"

#include "BlurredRect.h"
#include "AnimatedBones.h"
#include "RenderBones.h"
#include "serializers.h"

static std::array<bool, 256> s_button_pressed;

static std::vector<AnimatedBoneRect> draw_bones;
namespace bones
{
    BOOST_DESCRIBE_STRUCT(bones::AnimationBone::Data, (), (center, scale, rotation, color, value1, value2));
    BOOST_DESCRIBE_STRUCT(bones::KeyFrame, (), (anim_data, time));
    BOOST_DESCRIBE_STRUCT(bones::AnimationBone, (), (data, pivot, skeleton_id, local_bone_id, parent, next));
}
using namespace bones;

static nlohmann::json s_skeleton_data; //! contains all skeletons

Vec2 getCenter(glm::mat3 m)
{
    return {m[2][0], m[2][1]};
}
Vec2 getBoneCenter(BoneNodeId id)
{
    glm::mat3 world = g_animation_bones_world.at(id).world;
    return getCenter(world);
}
float getAngle(glm::mat3 m)
{
    return std::atan2(m[0][1], m[0][0]);
}
float getBoneAngle(BoneNodeId id)
{
    glm::mat3 world = g_animation_bones_world.at(id).world;
    return getAngle(world);
}
Vec2 getScale(glm::mat3 m)
{
    return {glm::length(glm::vec2(m[0][0], m[0][1])),
            glm::length(glm::vec2(m[1][0], m[1][1]))};
}
Vec2 getBoneScale(BoneNodeId id)
{
    glm::mat3 world = g_animation_bones_world.at(id).world;
    return getScale(world);
}

static EditorBone world2BonePoints(const glm::mat3 &world)
{
    Vec2 center = getCenter(world);
    Vec2 dir = utils::angle2dir(getAngle(world));
    Vec2 scale = getScale(world).x;
    return {
        center - dir * scale.x,
        center + dir * scale.x,
        scale.y};
}

static glm::mat3 bonePoints2World(EditorBone bone_points)
{
    Vec2 center = (bone_points.world_pos_start + bone_points.world_pos_end) / 2.f;
    Vec2 dir = bone_points.world_pos_start - bone_points.world_pos_end;
    Vec2 scale = {utils::norm(dir),
                  bone_points.scale_y};
    float angle = utils::dir2angle(dir);

    glm::mat3 world = glm::mat3(1);
    world = glm::translate(world, glm::vec2{center.x, center.y});
    world = glm::rotate(world, angle);
    world = glm::scale(world, glm::vec2{scale.x, scale.y});
    return world;
}

nlohmann::json exportSkeleton(const SkeletonDefinition &skeleton_def)
{
    nlohmann::json data;
    data["name"] = skeleton_def.name;

    //! export bone tree
    nlohmann::json &bones_data = data["bones"];
    struct BoneTreeWalker
    {
        BoneNodeId curr_id;
        BoneNodeId parent_id = NULL_BONE;
    };
    std::deque<BoneTreeWalker> to_visit = {{skeleton_def.root_id, NULL_BONE}};
    while (!to_visit.empty())
    {
        auto [curr_id, parent_id] = to_visit.back();
        to_visit.pop_back();

        const auto &bone = skeleton_def.bones.at(curr_id);
        const auto &name = skeleton_def.names.at(curr_id);

        bones_data.push_back(serialize(bone));
    }

    //! export animations
    nlohmann::json &animations_data = data["animations"];
    for (int i = 0; i < skeleton_def.animations.size(); ++i)
    {
        const SkeletonAnimation &anim = skeleton_def.animations.at(i);
        nlohmann::json anim_data;
        anim_data["cyclic"] = anim.cyclic;
        anim_data["duration"] = anim.duration;
        anim_data["name"] = anim.name;

        nlohmann::json &bone_frames_data = anim_data["bone_frames"];

        auto export_bone_keyframes = [&](const AnimationBone &bone, BoneNodeId local_id)
        {
            KeyFrameId curr = anim.bone_framelist.at(local_id).head;
            while (curr != NULL_KEYFRAME)
            {
                nlohmann::json frame_data = serialize(g_keyframes.at(curr));
                nlohmann::json frame_bone_data = {{"id", local_id}, {"frame", frame_data}};
                bone_frames_data.push_back(frame_bone_data);
                curr = g_keyframes.at(curr).next;
            }
        };
        skeleton_def.bones.forEachIndexed(export_bone_keyframes);

        animations_data.push_back(anim_data);
    }

    return data;
}

SkeletonAnimation importAnimation(const nlohmann::json &animation_data, const SkeletonDefinition &skeleton_def)
{
    SkeletonAnimation anim;
    const nlohmann::json &bone_frames_data = animation_data["bone_frames"];
    KeyFrameId prev_frame_id = NULL_KEYFRAME;
    for (const nlohmann::json &bone_frame_data : bone_frames_data)
    {
        BoneNodeId local_id = (BoneNodeId)bone_frame_data.at("id");
        KeyFrame frame = deserialize<KeyFrame>(bone_frame_data.at("id"));
        prev_frame_id = insertFrame(anim, local_id, frame);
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
    m_layers.getCanvas("Window").registerDrawable<AnimatedBoneRect>();
    m_layers.getCanvas("Window").addShader("roundedRect", "general/blurredRect.vert", "general/roundedRect.frag");
    m_layers.getCanvas("Window").addShader("skewedRoundedRect", "general/blurredRect.vert", "general/skewedRoundedRect.frag");

    render::initBones();

    makeUI();
}

void AnimationEditorScreen::handleEvent(const SDL_Event &event)
{

    ImGui_ImplSDL2_ProcessEvent(&event);

    ImGuiIO &io = ImGui::GetIO();
    if (io.WantCaptureKeyboard && (event.type == SDL_KEYDOWN || event.type == SDL_KEYUP))
    {
        return;
    }
    if (io.WantCaptureMouse &&
        (event.type == SDL_MOUSEBUTTONDOWN || event.type == SDL_MOUSEBUTTONUP ||
         event.type == SDL_MOUSEMOTION || event.type == SDL_MOUSEWHEEL))
    {
        return;
    }

    switch (event.type)
    {
    case SDL_MOUSEBUTTONDOWN:
    {
        handleMouseDownEvent(event.button);
        break;
    }
    case SDL_MOUSEBUTTONUP:
    {
        handleMouseUpEvent(event.button);
        break;
    }
    case SDL_MOUSEMOTION:
    {

        handleMouseMotion(event.motion);
        break;
    }
    case SDL_KEYDOWN:
    {
        handleKeyDownEvent(event.key);
        break;
    }
    case SDL_KEYUP:
    {
        handleKeyUpEvent(event.key);
        break;
    }
    }
}

void AnimationEditorScreen::handleMouseMotion(const SDL_MouseMotionEvent &motion)
{
}

void AnimationEditorScreen::handleMouseUpEvent(const SDL_MouseButtonEvent &mouse)
{
    if (mouse.button == SDL_BUTTON_LEFT)
    {
        m_left_button_held = false;
        m_selected_arrow_id = m_adjust_arrows.size();
        m_dragging_bone = false;
    }
}

static SkeletonId findSkeletonId(SkeletonId definition_id)
{
    SkeletonId id = g_skeletons.find([=](const Skeleton &skel)
                                     { return skel.definition_id == definition_id; });
    if (id == -1)
    {
        return NULL_SKELETON;
    }
    return id;
}
static BoneNodeId findBoneId(const Skeleton &skel, BoneNodeId local_bone_id)
{
    BoneNodeId curr = skel.bone_root_id;
    while (curr != NULL_BONE)
    {
        const AnimationBone &bone = g_animation_bones.at(curr);
        if (bone.local_bone_id == local_bone_id)
        {
            return curr;
        }
        curr = bone.next;
    }

    return curr;
}

void AnimationEditorScreen::handleMouseDownEvent(const SDL_MouseButtonEvent &mouse)
{
    SkeletonId drawn_skeleton_id = findSkeletonId(m_selected_skeleton_def_id);
    auto mouse_pos = m_window.getMouseInWorld();
    if (mouse.button == SDL_BUTTON_LEFT)
    {

        if (!m_left_button_held)
        {
            m_left_button_held = true;

            bool clicked_bone = false;
            //! check if we clicked a bone
            const Skeleton &selected_skeleton = g_skeletons.at(drawn_skeleton_id);
            bones::BoneNodeId curr = selected_skeleton.bone_root_id;
            bones::BoneNodeId count = selected_skeleton.bone_count;
            for (int i = 0; i < count; ++i)
            {
                const AnimationBone &bone = g_animation_bones.at(curr);
                const AnimationBoneWorld &bone_world = g_animation_bones_world.at(curr);
                curr = bone.next;

                glm::mat3 m = bone_world.world;
                ConvexPolygon rect;
                rect.setRotation(getAngle(m));
                rect.setPosition(getCenter(m));
                rect.setScale(getScale(m));
                if (rect.isIn(mouse_pos))
                {
                    m_selected_local_bone_id = bone.local_bone_id;
                    m_click_world_offset = mouse_pos - rect.getPosition();
                    clicked_bone = true;
                }
            }

            if (m_action == Action::Translation && clicked_bone)
            {
                m_dragging_bone = true;
                m_start_click_world_pos = mouse_pos;
            }
            if (m_action == Action::Rotation && m_selected_local_bone_id != NULL_BONE)
            {
                m_start_click_world_pos = mouse_pos;
                BoneNodeId global_bone_id = findBoneId(selected_skeleton, m_selected_local_bone_id);
                m_rotation_when_clicked = getBoneAngle(global_bone_id);
            }

            if (m_action == Action::Scale && m_selected_local_bone_id != NULL_BONE)
            {
                auto selected_arrow_it = std::find_if(begin(m_adjust_arrows), end(m_adjust_arrows), [=](AdjustArrow &arrow)
                                                      { return arrow.shape.isIn(mouse_pos); });
                if (selected_arrow_it != end(m_adjust_arrows))
                {
                    m_scale_when_clicked = getBoneScale(findBoneId(g_skeletons.at(drawn_skeleton_id), m_selected_local_bone_id));
                    m_arrow_pos_when_clicked = selected_arrow_it->shape.getPosition();
                    m_selected_arrow_id = selected_arrow_it - begin(m_adjust_arrows);
                }
            }
        }
    }
}
void AnimationEditorScreen::handleKeyDownEvent(const SDL_KeyboardEvent &key)
{
    s_button_pressed.at(key.keysym.scancode) = true;
    if (key.keysym.sym == SDLK_ESCAPE)
    {
        m_action = Action::Selection;
    }
}
void AnimationEditorScreen::handleKeyUpEvent(const SDL_KeyboardEvent &key)
{
    s_button_pressed.at(key.keysym.scancode) = false;
}

void AnimationEditorScreen::update(float dt)
{
    m_scheduler.update(dt);

    if (s_button_pressed[SDL_SCANCODE_G])
    {
        m_action = Action::Translation;
    }
    else if (s_button_pressed[SDL_SCANCODE_S])
    {
        m_action = Action::Scale;
    }
    else if (s_button_pressed[SDL_SCANCODE_R])
    {
        m_action = Action::Rotation;
    }
    else if (s_button_pressed[SDL_SCANCODE_ESCAPE])
    {
        m_action = Action::Selection;
    }

    SkeletonId drawn_skeleton_id = findSkeletonId(m_selected_skeleton_def_id);
    if (m_selected_local_bone_id != NULL_BONE && drawn_skeleton_id != NULL_SKELETON)
    {
        if (m_left_button_held)
        {
            switch (m_action)
            {
            case Action::Translation:
            {
                performTranslation(dt);
                break;
            }
            case Action::Rotation:
            {
                performRotation(dt);
                break;
            }
            case Action::Scale:
            {
                performScale(dt);
                break;
            }
            }
        }

        BoneNodeId global_bone_id = findBoneId(g_skeletons.at(drawn_skeleton_id),
                                               m_selected_local_bone_id);
        //! calculate adjust arrows positions
        float pi = std::numbers::pi_v<float>;
        Vec2 center = getBoneCenter(global_bone_id);
        Vec2 scale = getBoneScale(global_bone_id) + Vec2{10, 10}; //! offset by arrow size
        Vec2 dir = utils::angle2dir(getBoneAngle(global_bone_id));
        float arrow_scale = std::min(scale.x, scale.y) / 8.f;

        //! corners
        m_adjust_arrows[0].scale_dir = {+1, +1};
        m_adjust_arrows[1].scale_dir = {-1, +1};
        m_adjust_arrows[2].scale_dir = {-1, -1};
        m_adjust_arrows[3].scale_dir = {+1, -1};
        //! corners
        m_adjust_arrows[0].shape.setPosition(center + utils::rotate(Vec2{scale.x, scale.y}, dir));
        m_adjust_arrows[1].shape.setPosition(center + utils::rotate(Vec2{-scale.x, scale.y}, dir));
        m_adjust_arrows[2].shape.setPosition(center + utils::rotate(Vec2{-scale.x, -scale.y}, dir));
        m_adjust_arrows[3].shape.setPosition(center + utils::rotate(Vec2{scale.x, -scale.y}, dir));

        m_adjust_arrows[0].shape.setRotation(+1. * pi / 4.f);
        m_adjust_arrows[1].shape.setRotation(+3. * pi / 4.f);
        m_adjust_arrows[2].shape.setRotation(-3. * pi / 4.f);
        m_adjust_arrows[3].shape.setRotation(-1. * pi / 4.f);

        m_adjust_arrows[0].shape.setScale(arrow_scale, arrow_scale);
        m_adjust_arrows[1].shape.setScale(arrow_scale, arrow_scale);
        m_adjust_arrows[2].shape.setScale(arrow_scale, arrow_scale);
        m_adjust_arrows[3].shape.setScale(arrow_scale, arrow_scale);
        //! sides
        m_adjust_arrows[4].scale_dir = {+1, 0};
        m_adjust_arrows[5].scale_dir = {0, +1};
        m_adjust_arrows[6].scale_dir = {-1, 0};
        m_adjust_arrows[7].scale_dir = {0, -1};

        m_adjust_arrows[4].shape.setPosition(center + utils::rotate(Vec2{scale.x, 0.f}, dir));
        m_adjust_arrows[5].shape.setPosition(center + utils::rotate(Vec2{0.f, scale.y}, dir));
        m_adjust_arrows[6].shape.setPosition(center + utils::rotate(Vec2{-scale.x, 0.f}, dir));
        m_adjust_arrows[7].shape.setPosition(center + utils::rotate(Vec2{0.f, -scale.y}, dir));

        m_adjust_arrows[4].shape.setRotation(0. * pi / 2.f);
        m_adjust_arrows[5].shape.setRotation(1. * pi / 2.f);
        m_adjust_arrows[6].shape.setRotation(2. * pi / 2.f);
        m_adjust_arrows[7].shape.setRotation(3. * pi / 2.f);

        m_adjust_arrows[4].shape.setScale(arrow_scale, arrow_scale);
        m_adjust_arrows[5].shape.setScale(arrow_scale, arrow_scale);
        m_adjust_arrows[6].shape.setScale(arrow_scale, arrow_scale);
        m_adjust_arrows[7].shape.setScale(arrow_scale, arrow_scale);
    }

    if (m_animation_running)
    {
        bones::animateBones(dt);
    }
    bones::updateWorld();
}

void AnimationEditorScreen::performTranslation(float dt)
{
    if (!m_dragging_bone)
    {
        return;
    }

    SkeletonId drawn_skeleton_id = findSkeletonId(m_selected_skeleton_def_id);
    Vec2 mouse_pos = m_window.getMouseInWorld();
    const Skeleton &selected_skeleton = g_skeletons.at(drawn_skeleton_id);
    BoneNodeId global_bone_id = findBoneId(selected_skeleton,
                                           m_selected_local_bone_id);
    assert(global_bone_id != NULL_BONE);

    glm::mat3 parent_world = selected_skeleton.world;
    if (global_bone_id != selected_skeleton.bone_root_id)
    {
        parent_world = g_animation_bones_world.at(g_animation_bones.at(global_bone_id).parent).world;
    }

    glm::mat3 old_world = g_animation_bones_world.at(global_bone_id).world;
    Vec2 old_scale = getBoneScale(global_bone_id);
    float old_rotation = getBoneAngle(global_bone_id);
    Vec2 world_translation = mouse_pos - m_click_world_offset;

    //! calculate new local transform of the selected bone
    glm::mat3 new_world = glm::mat3(1);
    new_world = glm::translate(new_world, glm::vec2(world_translation.x, world_translation.y));
    new_world = glm::rotate(new_world, old_rotation);
    new_world = glm::scale(new_world, glm::vec2(old_scale.x, old_scale.y));
    // new_world = glm::translate(old_world, glm::vec2(mouse_pos.x, mouse_pos.y));
    glm::mat3 new_local = glm::inverse(parent_world) * new_world;

    //! set the data of the bone as well as change the definition
    AnimationBone::Data local_data = g_animation_bones.at(global_bone_id).data;
    local_data.center = Vec2{new_local[2][0], new_local[2][1]};
    g_animation_bones.at(global_bone_id).data = local_data;
    g_skeleton_definitions.at(m_selected_skeleton_def_id).bones.at(m_selected_local_bone_id).data = local_data;
}

void AnimationEditorScreen::performRotation(float dt)
{
    SkeletonId drawn_skeleton_id = findSkeletonId(m_selected_skeleton_def_id);
    Vec2 mouse_pos = m_window.getMouseInWorld();
    const Skeleton &selected_skeleton = g_skeletons.at(drawn_skeleton_id);
    BoneNodeId global_bone_id = findBoneId(selected_skeleton,
                                           m_selected_local_bone_id);
    assert(global_bone_id != NULL_BONE);

    glm::mat3 parent_world = selected_skeleton.world;
    if (global_bone_id != selected_skeleton.bone_root_id)
    {
        parent_world = g_animation_bones_world.at(g_animation_bones.at(global_bone_id).parent).world;
    }

    glm::mat3 old_world = g_animation_bones_world.at(global_bone_id).world;
    Vec2 old_pos = getCenter(old_world);
    Vec2 old_scale = getScale(old_world);
    Vec2 dir_when_clicked = m_start_click_world_pos - old_pos;
    Vec2 dir = mouse_pos - old_pos;
    float new_angle = +(utils::dir2angle(dir) - utils::dir2angle(dir_when_clicked)) + m_rotation_when_clicked;

    //! calculate new local transform of the selected bone
    glm::mat3 new_world = glm::mat3(1);
    new_world = glm::translate(new_world, glm::vec2(old_pos.x, old_pos.y));
    new_world = glm::rotate(new_world, new_angle);
    new_world = glm::scale(new_world, glm::vec2(old_scale.x, old_scale.y));
    // new_world = glm::translate(old_world, glm::vec2(mouse_pos.x, mouse_pos.y));
    glm::mat3 new_local = glm::inverse(parent_world) * new_world;

    //! set the data of the bone as well as change the definition
    AnimationBone::Data local_data = g_animation_bones.at(global_bone_id).data;
    local_data.rotation = getAngle(new_local);
    g_animation_bones.at(global_bone_id).data = local_data;
    g_skeleton_definitions.at(m_selected_skeleton_def_id).bones.at(m_selected_local_bone_id).data = local_data;
}
void AnimationEditorScreen::performScale(float dt)
{
    SkeletonId drawn_skeleton_id = findSkeletonId(m_selected_skeleton_def_id);
    if (m_selected_arrow_id == m_adjust_arrows.size())
    {
        return;
    }
    Vec2 mouse_pos = m_window.getMouseInWorld();
    const AdjustArrow &clicked_arrow = m_adjust_arrows.at(m_selected_arrow_id);

    const Skeleton &selected_skeleton = g_skeletons.at(drawn_skeleton_id);
    BoneNodeId global_bone_id = findBoneId(selected_skeleton,
                                           m_selected_local_bone_id);
    assert(global_bone_id != NULL_BONE);

    glm::mat3 parent_world = selected_skeleton.world;
    if (global_bone_id != selected_skeleton.bone_root_id)
    {
        parent_world = g_animation_bones_world.at(g_animation_bones.at(global_bone_id).parent).world;
    }

    glm::mat3 old_world = g_animation_bones_world.at(global_bone_id).world;
    auto old_local = g_animation_bones.at(global_bone_id).data;
    Vec2 old_pos = getBoneCenter(global_bone_id);
    float old_rotation = getBoneAngle(global_bone_id);
    Vec2 mouse_offset_world = mouse_pos - m_arrow_pos_when_clicked;
    Vec2 mouse_offset_local = utils::rotate(mouse_offset_world, -old_rotation);
    Vec2 new_scale = m_scale_when_clicked + Vec2{clicked_arrow.scale_dir.x * mouse_offset_local.x,
                                                 clicked_arrow.scale_dir.y * mouse_offset_local.y};

    //! calculate new local transform of the selected bone
    glm::mat3 new_world = glm::mat3(1);
    new_world = glm::translate(new_world, glm::vec2(old_pos.x, old_pos.y));
    new_world = glm::rotate(new_world, old_rotation);
    new_world = glm::scale(new_world, glm::vec2(new_scale.x, new_scale.y));
    // new_world = glm::translate(old_world, glm::vec2(mouse_pos.x, mouse_pos.y));
    glm::mat3 new_local = glm::inverse(parent_world) * new_world;

    //! set the data of the bone as well as change the definition
    AnimationBone::Data local_data = g_animation_bones.at(global_bone_id).data;
    local_data.scale = getScale(new_local);
    g_animation_bones.at(global_bone_id).data = local_data;
    g_skeleton_definitions.at(m_selected_skeleton_def_id).bones.at(m_selected_local_bone_id).data = local_data;
}

void drawArrow(Renderer &canvas, Vec2 pos, Vec2 dir, Vec2 size, float shaft_length, Color color)
{
    // Perpendicular to direction
    Vec2 norm = {-dir.y, dir.x};

    const float shaft_half_width = size.x * 0.5f;
    const float head_half_width = size.y * 0.7f;

    // Shaft
    Vec2 shaft_start = pos;
    Vec2 shaft_end = pos + dir * shaft_length;

    Vec2 shaft_bl = shaft_start - norm * shaft_half_width;
    Vec2 shaft_br = shaft_start + norm * shaft_half_width;
    Vec2 shaft_el = shaft_end - norm * shaft_half_width;
    Vec2 shaft_er = shaft_end + norm * shaft_half_width;

    // Arrow head
    Vec2 tip = shaft_end + dir * size.y;
    Vec2 head_l = shaft_end - norm * head_half_width;
    Vec2 head_r = shaft_end + norm * head_half_width;

    std::vector<Vertex> tri;
    tri.reserve(9);

    // Shaft rectangle: 2 triangles
    tri.push_back(Vertex{.pos = shaft_bl, .color = color});
    tri.push_back(Vertex{.pos = shaft_br, .color = color});
    tri.push_back(Vertex{.pos = shaft_er, .color = color});

    tri.push_back(Vertex{.pos = shaft_bl, .color = color});
    tri.push_back(Vertex{.pos = shaft_er, .color = color});
    tri.push_back(Vertex{.pos = shaft_el, .color = color});

    // Arrow head: triangle
    tri.push_back(Vertex{.pos = head_l, .color = color});
    tri.push_back(Vertex{.pos = tip, .color = color});
    tri.push_back(Vertex{.pos = head_r, .color = color});

    canvas.drawVertices(tri);
}

void AnimationEditorScreen::draw(Renderer &window)
{
    window.m_view = window.getDefaultView();
    auto win_size = window.getTargetSize();

    makeUI();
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
    drawAnimatedBones(m_layers.getCanvas("Window"), m_assets);

    if (m_selected_local_bone_id != NULL_BONE)
    {
        SkeletonId drawn_skeleton_id = findSkeletonId(m_selected_skeleton_def_id);
        BoneNodeId global_bone_id = findBoneId(g_skeletons.at(drawn_skeleton_id),
                                               m_selected_local_bone_id);
        switch (m_action)
        {
        case Action::Rotation:
        {
            Sprite arrow = m_assets.atlases.getSprite("ArrowClockwise");
            arrow.setPosition(getBoneCenter(global_bone_id));
            arrow.setScale(getBoneScale(global_bone_id) / 8.f);
            arrow.setRotation(getBoneAngle(global_bone_id));
            arrow.depth = 100;
            m_layers.getCanvas("Window").drawSprite(arrow);
            break;
        }
        case Action::Scale:
        {
            Renderer &canvas = m_layers.getCanvas("Window");

            for (auto &[arrow, scale_dir] : m_adjust_arrows)
            {
                bool arrow_hovered = arrow.isIn(m_window.getMouseInWorld());
                drawArrow(canvas,
                          arrow.getPosition(),
                          utils::angle2dir(getBoneAngle(global_bone_id) + arrow.getRotation()),
                          arrow.getScale(),
                          arrow.getScale().y * 1.3,
                          arrow_hovered ? Color{0, 1, 1, 1} : Color{0, 0, 1, 1});
            }

            break;
        }
        }
    }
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

    if (ImGui::Begin("Skeletons"))
    {
        ImGui::Checkbox("Animation Running", &m_animation_running);
        ImGui::SameLine();
        ImGui::Checkbox("Show Bones", &m_show_bones);
        ImGui::SameLine();
        ImGui::Checkbox("Show Bodies", &m_show_bodies);

        bool name_is_unique =
            g_skeleton_definitions.find([this](const SkeletonDefinition &def)
                                        { return def.name == m_new_skeleton_name; });
        ImGui::InputText("Skeleton Name: ", &m_new_skeleton_name);
        ImGui::SameLine();
        if (name_is_unique)
        {
            if (ImGui::Button("Add Skeleton"))
            {
                SkeletonDefinition new_skeleton;
                new_skeleton.name = m_new_skeleton_name;
                m_selected_skeleton_def_id = g_skeleton_definitions.insert(new_skeleton);
                glm::mat3 world = glm::mat3(1);
                Vec2 win_size = m_window.getTargetSize();
                world = glm::translate(world, glm::vec2{win_size.x / 2.f, win_size.y / 2.f});
                world = glm::rotate(world, 0.f);
                world = glm::scale(world, glm::vec2(win_size.y / 8.f, win_size.y / 8.f));
                insertSkeleton(m_selected_skeleton_def_id, 0, world);
                m_selected_local_bone_parent_id = new_skeleton.root_id;
            }
        }
        else
        {
            ImGui::Text("Skeleton Name Exists!");
        }

        if (ImGui::BeginListBox("Skeletons Selection"))
        {
            auto draw_skeleton_selection = [this](SkeletonDefinition &def, SkeletonId id)
            {
                const bool is_selected = (id == m_selected_skeleton_def_id);
                const auto option_name = def.name;

                if (ImGui::Selectable(option_name.c_str(), is_selected))
                {
                    SkeletonId old_skeleton_id = findSkeletonId(m_selected_skeleton_def_id);
                    glm::mat3 world = g_skeletons.at(old_skeleton_id).world;
                    eraseSkeleton(old_skeleton_id);
                    m_selected_skeleton_def_id = id;
                    SkeletonId new_skeleton_id = insertSkeleton(m_selected_skeleton_def_id, 0, world);
                    m_selected_local_bone_id = g_skeleton_definitions.at(new_skeleton_id).root_id;
                }
                if (is_selected)
                {
                    ImGui::SetItemDefaultFocus();
                }
            };
            g_skeleton_definitions.forEachIndexed(draw_skeleton_selection);
            ImGui::EndListBox();
        }

        if (m_selected_skeleton_def_id != NULL_SKELETON)
        {
            assert(g_skeleton_definitions.contains(m_selected_skeleton_def_id));
            SkeletonDefinition &definition = g_skeleton_definitions.at(m_selected_skeleton_def_id);
            static AnimationBone new_bone;
            static std::string new_bone_name = "New Bone";

            bool definition_changed = false;
            //! bone editing buttons
            ImGui::InputText("Name: ", &new_bone_name);
            if (m_selected_local_bone_id != NULL_BONE && ImGui::Button("Insert Bone"))
            {
                m_selected_local_bone_id = definition.insertBone(m_selected_local_bone_id, new_bone);
                definition.names.at(m_selected_local_bone_id) = new_bone_name;

                definition_changed = true;
            }
            if (m_selected_local_bone_id != definition.root_id)
            {
                ImGui::SameLine();
                if (ImGui::Button("Erase Bone"))
                {
                    // BoneNodeId global_bone_id = findBoneId(g_skeletons.at(findSkeletonId(m_selected_skeleton_def_id)),
                    //                                        m_selected_local_bone_id);
                    bool success = definition.eraseBone(m_selected_local_bone_id);
                    if (success)
                    {
                        definition_changed = true;
                        m_selected_local_bone_id = NULL_BONE;
                    }
                }
            }

            if (m_selected_local_bone_id != NULL_BONE)
            {
                SkeletonAnimation &selected_anim = definition.animations.at(m_selected_anim_id);
                ImGui::InputFloat("Frame Time", &m_selected_time);
                ImGui::InputFloat("Duration", &selected_anim.duration);
                if (ImGui::Button("Insert KeyFrame"))
                {
                    BoneNodeId global_bone_id = findBoneId(g_skeletons.at(findSkeletonId(m_selected_skeleton_def_id)), m_selected_local_bone_id);
                    KeyFrame new_frame;
                    new_frame.anim_data = g_animation_bones.at(global_bone_id).data;
                    new_frame.time = m_selected_time;
                    m_selected_keyframe_id =
                        insertFrame(selected_anim,
                                    m_selected_local_bone_id,
                                    new_frame);
                }
                if (m_selected_keyframe_id != NULL_KEYFRAME)
                {
                    ImGui::SameLine();
                    if (ImGui::Button("Erase KeyFrame"))
                    {
                        eraseFrame(selected_anim,
                                   m_selected_local_bone_id,
                                   m_selected_keyframe_id);
                    }
                }
                //! show keyframes
                if (ImGui::BeginListBox("KeyFrames"))
                {
                    Skeleton &selected_skeleton = g_skeletons.at(findSkeletonId(m_selected_skeleton_def_id));
                    BoneNodeId bone_id = findBoneId(selected_skeleton, m_selected_local_bone_id);

                    KeyFrameId frame_id = selected_anim.bone_framelist.at(m_selected_local_bone_id).head;
                    while (frame_id != NULL_KEYFRAME)
                    {
                        const KeyFrame &frame = g_keyframes.at(frame_id);

                        const bool is_selected = (frame_id == m_selected_keyframe_id);
                        const std::string option_name = "Frame#" + std::to_string(frame_id);
                        if (ImGui::Selectable(option_name.c_str(), is_selected))
                        {
                            //! change current bone state to the frame and skeleton time to frame time
                            selected_skeleton.time = frame.time;
                            g_animation_bones.at(bone_id).data = frame.anim_data;
                            m_selected_keyframe_id = frame_id;
                        }
                        if (is_selected)
                        {
                            ImGui::SetItemDefaultFocus();
                        }
                        frame_id = frame.next;
                    }
                    ImGui::EndListBox();
                }
            }

            if (m_selected_keyframe_id != NULL_KEYFRAME)
            {
                AnimationBone::Data &transform = g_keyframes.at(m_selected_keyframe_id).anim_data;
                definition_changed |= ImGui::InputFloat2("Translation", &transform.center.x);
                definition_changed |= ImGui::InputFloat2("Scale", &transform.scale.x);
                definition_changed |= ImGui::InputFloat("Rotation", &transform.rotation);
                definition_changed |= ImGui::InputFloat4("Color", &transform.color.r);
            }
            if (definition_changed)
            {
                SkeletonId drawn_skeleton_id = findSkeletonId(m_selected_skeleton_def_id);
                glm::mat3 old_skeleton_world = g_skeletons.at(drawn_skeleton_id).world;
                eraseSkeleton(drawn_skeleton_id);
                insertSkeleton(m_selected_skeleton_def_id, 0, old_skeleton_world);
                // //! update the definition
                // definition.bones.at(m_selected_local_bone_id).data = g_keyframes.at(m_selected_keyframe_id).anim_data;
            }

            //! draw bone tree
            struct BoneTreeWalker
            {
                BoneNodeId curr_id;
                BoneNodeId parent_id = NULL_BONE;
            };
            std::deque<BoneTreeWalker> to_visit = {{definition.root_id, NULL_BONE}};
            while (!to_visit.empty())
            {
                auto [curr_id, parent_id] = to_visit.back();
                to_visit.pop_back();

                const auto &bone = definition.bones.at(curr_id);
                const auto &name = definition.names.at(curr_id);

                ImGuiTreeNodeFlags flags =
                    ImGuiTreeNodeFlags_OpenOnArrow |
                    ImGuiTreeNodeFlags_OpenOnDoubleClick;

                if (definition.children.at(curr_id).empty())
                {
                    flags |= ImGuiTreeNodeFlags_Leaf;
                }
                if (curr_id == m_selected_local_bone_id)
                {
                    flags |= ImGuiTreeNodeFlags_Selected;
                }

                bool open = ImGui::TreeNodeEx(
                    (void *)(intptr_t)curr_id,
                    flags,
                    "%s",
                    name.c_str());
                if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
                {
                    m_selected_local_bone_id = curr_id;
                }

                if (open)
                {
                    std::vector<BoneNodeId> children_local_ids = definition.children.at(curr_id);
                    for (BoneNodeId child_local_id : children_local_ids)
                    {
                        to_visit.push_back({child_local_id, curr_id});
                    }
                    ImGui::TreePop();
                }
            }
        }
    }
    ImGui::End();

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
            if (ImGui::Begin((std::string{window_state.name} + "##0").c_str(),
                             &window_state.is_open))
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
    SkeletonId drawn_skeleton_id = findSkeletonId(m_selected_skeleton_def_id);
    if (drawn_skeleton_id == NULL_SKELETON)
    {
        return;
    }

    //! in the editor, there is at most one skeleton!
    assert(g_skeletons.size() <= 1);
    Vec2 mouse_pos = canvas.getMouseInWorld();

    const Skeleton &selected_skeleton = g_skeletons.at(drawn_skeleton_id);
    bones::BoneNodeId curr = selected_skeleton.bone_root_id;
    bones::BoneNodeId count = selected_skeleton.bone_count;
    if (m_show_bodies)
    {
        for (int i = 0; i < count; ++i)
        {
            const AnimationBone &bone = g_animation_bones.at(curr);
            const AnimationBoneWorld &bone_world = g_animation_bones_world.at(curr);
            curr = bone.next;

            glm::mat3 world = bone_world.world;
            BlurredRect rect;
            rect.angle = getAngle(world);
            rect.pos = getCenter(world);
            rect.scale = getScale(world);
            rect.corner_radius = 0.2;
            rect.fill_color = bone.data.color;
            rect.outline_width = rect.scale.x * 0.05;
            rect.outline_color = m_selected_local_bone_id == bone.local_bone_id ? Color{0, 1, 0, 1} : rect.fill_color;
            canvas.drawBatched(rect, "roundedRect");
        }
    }
    if (m_show_bones)
    {
        curr = selected_skeleton.bone_root_id;
        for (int i = 0; i < count; ++i)
        {
            const AnimationBone &bone = g_animation_bones.at(curr);
            const AnimationBoneWorld &bone_world = g_animation_bones_world.at(curr);
            curr = bone.next;

            glm::mat3 world = bone_world.world;
            BlurredRect rect;
            rect.angle = getAngle(world);
            rect.pos = getCenter(world);
            rect.scale = {getScale(world).x, 5};
            rect.corner_radius = 0.1;
            rect.fill_color = bone.data.color;
            rect.outline_width = rect.scale.x * 0.05;
            rect.outline_color = m_selected_local_bone_id == bone.local_bone_id ? Color{0, 1, 0, 1} : rect.fill_color;
            //! shaft
            canvas.drawBatched(rect, "roundedRect");

            EditorBone points = world2BonePoints(bone_world.world);
            bool start_hovered = utils::dist(mouse_pos, points.world_pos_start) < 10;
            bool end_hovered = utils::dist(mouse_pos, points.world_pos_start) < 10;
            canvas.drawCricleBatched(points.world_pos_start, 10, start_hovered ? Color{0, 1, 1, 1} : Color{0, 0, 1, 0.6});
            canvas.drawCricleBatched(points.world_pos_end, 10, end_hovered ? Color{0, 1, 1, 1} : Color{0, 0, 1, 0.6});
        }
    }
}

void AnimationEditorScreen::activate()
{
}

void drawShaderUniforms(ShaderProgram &shader)
{
    auto &uniforms = shader.getUniforms().uniforms;

    for (auto &[key, uniform] : uniforms)
    {
        auto draw_ui_element = [&key, &shader, &uniform](auto &&v)
        {
            using T = std::decay_t<decltype(v)>;
            // if (drawSpecLine<T>(v, key))
            {
                shader.setUniform(key, v);
                uniform.needs_update = true;
            }
        };
        std::visit(draw_ui_element, uniform.value);
    }
}