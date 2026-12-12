#include "EditorScreen.h"

#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl2.h>
#include <imgui_stdlib.h>

#include "boost/describe.hpp"

#include "nlohmann/json.hpp"

#include "ViewMatrix.h"
#include "PostEffects.h"

#include "BlurredRect.h"
#include "serializers.h"
#include "Utils/RandomTools.h"
#include "MapGenerator.h"

#include "Agent.h"
#include "EnemySystemGPU.h"
#include "PathfindingGPU.h"
#include "MapRenderer.h"
#include "GPUBridge.h"
#include "Utils/IOUtils.h"

namespace fs = std::filesystem;

static fs::path s_save_dir = fs::path{RESOURCES_DIR} / "../WorldState/";

static bool s_left_button_held;
static bool s_right_button_held;
static std::array<bool, 1024> s_key_pushed;

static std::unordered_map<std::string, int> s_ui_key_registry;
static std::string registerKey(const std::string &ui_key)
{
    if (!s_ui_key_registry.contains(ui_key))
    {
        s_ui_key_registry[ui_key] = 0;
        return ui_key;
    }
    s_ui_key_registry.at(ui_key)++;
    return ui_key + "##" + std::to_string(s_ui_key_registry.at(ui_key));
}

template <class Fn1, class Fn2>
static void drawAlertButton(std::string button_text, const std::string &alert_text, Fn1 on_success, Fn2 on_failure)
{
    std::string header_text = registerKey("Alert");
    if (ImGui::Button(button_text.c_str()))
    {
        ImGui::OpenPopup(header_text.c_str());
    }

    ImVec2 center = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));

    if (ImGui::BeginPopupModal(header_text.c_str(), NULL, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::Text("%s", alert_text.c_str());
        ImGui::Separator();

        if (ImGui::Button("OK", ImVec2(120, 0)))
        {
            on_success();
            ImGui::CloseCurrentPopup();
        }
        if (ImGui::Button("Back", ImVec2(240, 0)))
        {
            on_failure();
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

template <class EnumType>
static bool drawEnumSelection(EnumType &value, const std::string &key_name)
{
    bool value_changed = false;
    if (ImGui::BeginListBox(key_name.c_str()))
    {
        auto draw_enum_value = [&](auto D)
        {
            bool is_selected = D.value == value;
            if (ImGui::Selectable(D.name, is_selected))
            {
                value = D.value;
                value_changed = true;
            }
            if (is_selected)
            {
                ImGui::SetItemDefaultFocus();
            }
        };
        boost::mp11::mp_for_each<boost::describe::describe_enumerators<EnumType>>(draw_enum_value);
        ImGui::EndListBox();
    }
    return value_changed;
}

template <class DataType>
static constexpr bool drawSpecLine(DataType &value, const std::string &key_name)
{
    auto ui_key = registerKey(key_name);

    bool value_changed = false;
    if constexpr (std::is_same_v<DataType, float>)
    {
        return ImGui::InputFloat(ui_key.c_str(), &value);
    }
    else if constexpr (std::is_same_v<DataType, glm::vec3>)
    {
        return ImGui::InputFloat3(ui_key.c_str(), &value.x);
    }
    else if constexpr (std::is_same_v<DataType, glm::vec4>)
    {
        return ImGui::InputFloat4(ui_key.c_str(), &value.x);
    }
    else if constexpr (std::is_same_v<DataType, utils::Vector2f> || std::is_same_v<DataType, glm::vec2>)
    {
        return ImGui::InputFloat2(ui_key.c_str(), &value.x);
    }
    else if constexpr (std::is_same_v<DataType, utils::Vector2i>)
    {
        return ImGui::InputInt2(ui_key.c_str(), &value.x);
    }
    else if constexpr (std::is_same_v<DataType, int>)
    {
        return ImGui::InputInt(ui_key.c_str(), &value);
    }
    else if constexpr (std::is_same_v<DataType, uint32_t>)
    {
        int new_value = value;
        if (ImGui::InputInt(ui_key.c_str(), (int *)&new_value))
        {
            value = std::max(0, new_value);
        }
    }
    else if constexpr (std::is_same_v<DataType, bool>)
    {
        return ImGui::Checkbox(ui_key.c_str(), &value);
    }
    else if constexpr (std::is_same_v<DataType, std::string>)
    {
        return ImGui::InputText(ui_key.c_str(), &value);
    }
    else if constexpr (std::is_same_v<DataType, ColorByte>)
    {
        float color_f[4] = {value.r / (255.f), value.g / (255.f), value.b / (255.f), value.a / (255.f)};
        bool changed_value = ImGui::ColorPicker4(ui_key.c_str(), color_f);
        value = {(u_int8_t)(color_f[0] * 255), (u_int8_t)(color_f[1] * 255), (u_int8_t)(color_f[2] * 255), (u_int8_t)(color_f[3] * 255)};
        return changed_value;
    }
    else if constexpr (std::is_same_v<DataType, Color>)
    {
        ImGui::TextColored(ImVec4(value.r, value.g, value.b, value.a), "%s", ui_key.c_str());
        return ImGui::InputFloat4(ui_key.c_str(), &value.r);
    }
    else if constexpr (std::is_enum_v<DataType>)
    {
        return drawEnumSelection(value, ui_key);
    }
    return false;
}

template <class Type,
          class MembersD = boost::describe::describe_members<Type, boost::describe::mod_any_access | boost::describe::mod_inherited>>
static bool drawUI(Type &params)
{
    bool value_changed = false;
    auto draw_member = [&](auto spec_member)
    {
        using MemberType = std::decay_t<decltype(params.*spec_member.pointer)>;
        if constexpr (boost::describe::has_describe_members<MemberType>::value)
        {
            value_changed |= drawUI<MemberType>(params.*spec_member.pointer);
        }
        else
        {
            value_changed |= drawSpecLine(params.*spec_member.pointer, spec_member.name);
        }
    };
    boost::mp11::mp_for_each<MembersD>(draw_member);
    return value_changed;
}

EditorScreen::EditorScreen(Renderer &window,
                           Assets &assets,
                           PostOffice &messenger,
                           const std::filesystem::path game_save_file)
    : m_messenger(messenger),
      m_assets(assets),
      m_window(window),
      m_camera(Vec2{0.f}, Vec2{0.f}, messenger),
      m_ui(m_window.getTarget())
{
    auto win_size = m_window.getTargetSize();
    std::filesystem::path shaders_directory = std::string{RESOURCES_DIR} + "Shaders/";
    m_layers.addLayer("Window", 2, {}, win_size.y, win_size.x);
    m_layers.getCanvas("Window").registerDrawable<BlurredRect>(m_assets.shaders.getShader(ShaderId::RoundedRect));
    m_layers.getCanvas("Window").registerDrawable<AnimatedSpritex>(m_assets.shaders.getShader(ShaderId::ElectroWall));

    TextureOptions bloom_tex_options;
    bloom_tex_options.wrap_x = TexWrapParam::ClampEdge;
    bloom_tex_options.wrap_y = TexWrapParam::ClampEdge;
    // bloom_tex_options.internal_format = TextureFormat::RGBA32F;
    // bloom_tex_options.format = TextureFormat::RGBA;
    bloom_tex_options.internal_format = TextureFormat::R11G11B10F;
    bloom_tex_options.format = TextureFormat::RGB;
    bloom_tex_options.data_type = TextureDataTypes::HalfFloat;
    bloom_tex_options.mag_param = TexMappingParam::Linear;
    bloom_tex_options.min_param = TexMappingParam::Linear;
    bloom_tex_options.mipmap_levels = 0;
    auto &bloom_layer = m_layers.addLayer("Bloom", 7, bloom_tex_options, win_size.x, win_size.y);
    bloom_layer.m_canvas.m_blend_factors = {BlendFactor::One, BlendFactor::One, BlendFactor::One, BlendFactor::OneMinusSrcAlpha};
    bloom_layer.m_canvas.setShadersPath(shaders_directory);
    bloom_layer.m_canvas.registerDrawable<AnimatedSpritex>();
    bloom_layer.m_canvas.registerDrawable<BlurredRect>(m_assets.shaders.getShader(ShaderId::RoundedRect));
    BloomParams bloom_params;
    bloom_params.mip_count = 2;
    bloom_layer.addEffect(std::make_unique<BloomPhysical>(win_size.x, win_size.y, bloom_tex_options));

    makeUI();
    resetCameraToMap();
    if (!std::filesystem::exists(game_save_file))
    {
        return;
    }

    m_game_savefile_name = game_save_file.stem().string();
    m_game_savefile_path = game_save_file;
    nlohmann::json game_json_data = utils::loadJson(game_save_file.c_str());
    data = importGameData(game_json_data);
    resetCameraToMap();

    agents::onMapSizeChanged(data.map.map_size);
    render::onMapSizeChanged(data.map.map_size);
    pathfinding::onMapSizeChanged(data.map.map_size);
    data.map.updateOnGpu();
    render::updateTileMapOnGpu(data.map);

    glm::vec2 center = {data.map.dim().x / 2.f, data.map.dim().y * 0.1};
    m_camera3.setPosition(glm::vec3(center, 40 * TILE_DIM));
    m_camera3.setDirection(glm::vec3(0, 0.4, -1));
    m_camera3.setViewport(m_window.getTargetSize().x, m_window.getTargetSize().y);
}

void clampCameraScale(Camera &camera, float max_size_x)
{
    Vec2 cam_size = camera.getView().getSize();
    float max_size_y = cam_size.y / cam_size.x * max_size_x;
    if (cam_size.x > max_size_x)
    {
        camera.setSize({max_size_x, max_size_y});
    }
}

void EditorScreen::resetCameraToMap()
{
    float view_width = data.map.dim().x / 2.f;
    m_camera.setSize(Vec2{view_width, view_width * m_window.getTarget().getAspect()});
    m_camera.setPostition(data.map.center());
}

void clampCameraPosInRect(Camera &camera, Rectf rect)
{
    Vec2 cam_scale = camera.getView().getScale();
    Vec2 cam_pos = camera.getView().getCenter();
    utils::Vector2f camera_min_pos = Vec2{rect.pos_x, rect.pos_y} + cam_scale;
    utils::Vector2f camera_max_pos = Vec2{rect.pos_x + rect.width, rect.pos_y + rect.height} - cam_scale;

    camera.setPostition(
        {std::clamp(cam_pos.x, camera_min_pos.x, camera_max_pos.y),
         std::clamp(cam_pos.y, camera_min_pos.y, camera_max_pos.y)});
}

void EditorScreen::handleWheelEvent(const SDL_MouseWheelEvent &wheel)
{
    Map &map = data.map;
    float aspect = m_window.getTarget().getAspect();

    Vec2 min_camera_size = {TILE_DIM, TILE_DIM * aspect};
    Vec2 max_camera_size = {map.map_size.x * TILE_DIM, map.map_size.y * TILE_DIM * aspect};
    if (wheel.y > 0)
    {
        m_camera.zoom(0.9f);
        m_camera3.zoom(1.1f);
        Vec2 size = m_camera.getView().getSize();
        // m_camera.setSize(size);
    }
    else if (wheel.y < 0)
    {
        m_camera.zoom(1. / 0.9f);
        m_camera3.zoom(+0.9f);
        Vec2 size = m_camera.getView().getSize();
        // m_camera.setSize({std::min(max_camera_size.x, size.x), std::min(max_camera_size.y, size.y)});
    }

    float threshold = 16. * TILE_DIM;
    // clampCameraPosInRect(m_camera, Rectf{-threshold, -threshold,
    //                                      map.dim().x + 2.f * threshold, map.dim().y + 2.f * threshold});
}

void EditorScreen::handleEvent(const SDL_Event &event)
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

    if (m_ui.handleEvent(event))
    {
        return;
    }

    switch (event.type)
    {
    case SDL_WINDOWEVENT:
    {
        if (!(event.window.event == SDL_WINDOWEVENT_RESIZED ||
              event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED))
        {
            break;
        }
        int new_width = event.window.data1;
        int new_height = event.window.data2;
        float new_aspect = (float)(new_height) / (float)new_width;

        //! check orientation mode and resize camera accordingly
        m_layers.resize(g_game_settings.resolution_scale * new_width,
                        g_game_settings.resolution_scale * new_height);
        break;
    }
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
    case SDL_MOUSEWHEEL:
    {
        handleWheelEvent(event.wheel);
        break;
    }
    case SDL_KEYUP:
    {
        handleKeyUpEvent(event.key);
        break;
    }
    }
}

void EditorScreen::handleMouseMotion(const SDL_MouseMotionEvent &motion)
{
}

void EditorScreen::handleMouseUpEvent(const SDL_MouseButtonEvent &mouse)
{
    if (mouse.button == SDL_BUTTON_LEFT)
    {
        s_left_button_held = false;
        m_dragging_spawn_wave_event = false;

        if (s_key_pushed[SDL_SCANCODE_H])
        {
            Vec2 mouse_pos = getMousePos();
            TileCoord mouse_coord = tileCoordAt(mouse_pos);
            TileCoord brush_lower_left = {
                std::clamp(mouse_coord.x, m_map_edit.rect_size.x / 2u, data.map.map_size.x),
                std::clamp(mouse_coord.y, m_map_edit.rect_size.y / 2u, data.map.map_size.y)};
            brush_lower_left -= m_map_edit.rect_size / 2u;
            elevateTilesInRect(data.map, brush_lower_left, m_map_edit.rect_size);
            render::constructGround(data.map);
        }
    }
    if (mouse.button == SDL_BUTTON_RIGHT)
    {
        s_right_button_held = false;
    }
}

void EditorScreen::handleMouseDownEvent(const SDL_MouseButtonEvent &mouse)
{
    Vec2 mouse_pos = getMousePos();
    if (mouse.button == SDL_BUTTON_LEFT)
    {
        s_left_button_held = true;

        m_selected_map_slot_id = selectMapSlot(mouse_pos);
        if (m_selected_map_slot_id != NULL_MAP_SLOT)
        {
            return;
        }
        if (selectSpawnWaveEventAt(getMousePos()))
        {
            return;
        }
    }

    //! select with right click
    if (mouse.button == SDL_BUTTON_RIGHT)
    {
        s_right_button_held = true;

        //! if clicking on selected slot create some UI?
        if (m_selected_map_slot_id < data.map_slots.size())
        {
            m_selected_map_slot_id = NULL_MAP_SLOT;
        }
        else
        {
            m_selected_map_slot_id = NULL_MAP_SLOT;
        }
    }
}

bool EditorScreen::selectSpawnWaveEventAt(Vec2 mouse_pos)
{
    TileCoord clicked_coord = tileCoordAt(mouse_pos);
    std::size_t clicked_event_index = NULL_EVENT_INDEX;
    const float marker_hit_radius = TILE_DIM * 0.4f;
    auto eventMarkerHit = [&](std::size_t event_index)
    {
        const GameplayEvent &event = data.events.at(event_index);
        if (!std::holds_alternative<SpawnEnemiesEvent>(event.data))
        {
            return false;
        }
        Vec2 marker_pos = event.icon_position;
        Vec2 displacement = mouse_pos - marker_pos;
        return utils::dot(displacement, displacement) <= marker_hit_radius * marker_hit_radius;
    };
    auto eventHasSpawnTile = [&](std::size_t event_index)
    {
        const GameplayEvent &event = data.events.at(event_index);
        if (!std::holds_alternative<SpawnEnemiesEvent>(event.data))
        {
            return false;
        }
        const auto &tile_coords = std::get<SpawnEnemiesEvent>(event.data).tile_coords;
        return std::find(begin(tile_coords), end(tile_coords), clicked_coord) != end(tile_coords);
    };

    if (eventSelected() && eventMarkerHit(m_selected_event_index))
    {
        clicked_event_index = m_selected_event_index;
    }
    else
    {
        for (std::size_t event_index = data.events.size(); event_index > 0; --event_index)
        {
            std::size_t candidate_index = event_index - 1;
            if (eventMarkerHit(candidate_index))
            {
                clicked_event_index = candidate_index;
                break;
            }
        }
    }

    m_dragging_spawn_wave_event = clicked_event_index != NULL_EVENT_INDEX;
    if (clicked_event_index == NULL_EVENT_INDEX)
    {
        if (eventSelected() && eventHasSpawnTile(m_selected_event_index))
        {
            clicked_event_index = m_selected_event_index;
        }
        else
        {
            for (std::size_t event_index = data.events.size(); event_index > 0; --event_index)
            {
                std::size_t candidate_index = event_index - 1;
                if (eventHasSpawnTile(candidate_index))
                {
                    clicked_event_index = candidate_index;
                    break;
                }
            }
        }
    }

    if (clicked_event_index == NULL_EVENT_INDEX)
    {
        return false;
    }

    m_selected_event_index = clicked_event_index;
    m_control_state = ControlState::Event;
    m_selected_map_slot_id = NULL_MAP_SLOT;
    if (m_dragging_spawn_wave_event)
    {
        m_spawn_wave_drag_offset = data.events.at(clicked_event_index).icon_position - mouse_pos;
    }
    else
    {
        s_left_button_held = false;
    }
    return true;
}

void EditorScreen::updateSpawnWaveEventDrag(Vec2 mouse_pos)
{
    if (!m_dragging_spawn_wave_event || !s_left_button_held || !eventSelected() ||
        !std::holds_alternative<SpawnEnemiesEvent>(data.events.at(m_selected_event_index).data))
    {
        return;
    }

    GameplayEvent &event = data.events.at(m_selected_event_index);
    auto &tile_coords = std::get<SpawnEnemiesEvent>(event.data).tile_coords;
    Vec2 old_marker_pos = event.icon_position;
    Vec2 new_marker_pos = mouse_pos + m_spawn_wave_drag_offset;
    Vec2 map_size = data.map.dim();
    new_marker_pos.x = std::clamp(new_marker_pos.x, TILE_DIM / 2.f, map_size.x - TILE_DIM / 2.f);
    new_marker_pos.y = std::clamp(new_marker_pos.y, TILE_DIM / 2.f, map_size.y - TILE_DIM / 2.f);

    TileCoord old_marker_tile = tileCoordAt(old_marker_pos);
    TileCoord new_marker_tile = tileCoordAt(new_marker_pos);
    int32_t delta_x = static_cast<int32_t>(new_marker_tile.x) - static_cast<int32_t>(old_marker_tile.x);
    int32_t delta_y = static_cast<int32_t>(new_marker_tile.y) - static_cast<int32_t>(old_marker_tile.y);

    if (!tile_coords.empty())
    {
        uint32_t min_x = tile_coords.front().x;
        uint32_t max_x = tile_coords.front().x;
        uint32_t min_y = tile_coords.front().y;
        uint32_t max_y = tile_coords.front().y;
        for (TileCoord coord : tile_coords)
        {
            min_x = std::min(min_x, coord.x);
            max_x = std::max(max_x, coord.x);
            min_y = std::min(min_y, coord.y);
            max_y = std::max(max_y, coord.y);
        }

        delta_x = std::clamp(delta_x,
                             -static_cast<int32_t>(min_x),
                             static_cast<int32_t>(data.map.map_size.x - 1u - max_x));
        delta_y = std::clamp(delta_y,
                             -static_cast<int32_t>(min_y),
                             static_cast<int32_t>(data.map.map_size.y - 1u - max_y));

        for (TileCoord &coord : tile_coords)
        {
            coord.x = static_cast<uint32_t>(static_cast<int32_t>(coord.x) + delta_x);
            coord.y = static_cast<uint32_t>(static_cast<int32_t>(coord.y) + delta_y);
        }
        new_marker_pos.x += TILE_DIM * static_cast<float>(delta_x -
                                                          (static_cast<int32_t>(new_marker_tile.x) -
                                                           static_cast<int32_t>(old_marker_tile.x)));
        new_marker_pos.y += TILE_DIM * static_cast<float>(delta_y -
                                                          (static_cast<int32_t>(new_marker_tile.y) -
                                                           static_cast<int32_t>(old_marker_tile.y)));
    }
    event.icon_position = new_marker_pos;
}

void EditorScreen::handleKeyDownEvent(const SDL_KeyboardEvent &key)
{
    Vec2 mouse_pos = getMousePos();
    s_key_pushed.at(key.keysym.scancode) = true;

    auto key_sym = key.keysym.sym;
    if (key_sym == SDLK_ESCAPE)
    {
        m_event_pos_selecting = false;
        m_selected_map_slot_id = NULL_MAP_SLOT;
    }

    if (key_sym == SDLK_d && m_selected_map_slot_id < data.map_slots.size())
    {
        data.map_slots.erase(begin(data.map_slots) + m_selected_map_slot_id);
        m_selected_map_slot_id = NULL_MAP_SLOT;
    }

    if (!m_map_edit.fixed_movement)
    {

        if (key_sym == SDLK_x && (key.keysym.mod & KMOD_LSHIFT) == 0u)
        {
            m_map_edit.fixed_movement = true;
            m_map_edit.fixed_movement_dir = {1, 0};
            m_map_edit.fixed_movement_start_pos = snapToGrid(mouse_pos) + Vec2{TILE_DIM / 2.f};
        }
        if (key_sym == SDLK_x && (key.keysym.mod & KMOD_LSHIFT) != 0u)
        {
            m_map_edit.fixed_movement = true;
            m_map_edit.fixed_movement_dir = {1, 1};
            m_map_edit.fixed_movement_start_pos = snapToGrid(mouse_pos) + Vec2{TILE_DIM / 2.f};
        }
        if (key_sym == SDLK_y && (key.keysym.mod & KMOD_LSHIFT) == 0u)
        {
            m_map_edit.fixed_movement = true;
            m_map_edit.fixed_movement_dir = {0, 1};
            m_map_edit.fixed_movement_start_pos = snapToGrid(mouse_pos) + Vec2{TILE_DIM / 2.f};
        }
        if (key_sym == SDLK_y && (key.keysym.mod & KMOD_LSHIFT) != 0u)
        {
            m_map_edit.fixed_movement = true;
            m_map_edit.fixed_movement_dir = {-1, 1};
            m_map_edit.fixed_movement_start_pos = snapToGrid(mouse_pos) + Vec2{TILE_DIM / 2.f};
        }
    }
}

void EditorScreen::handleKeyUpEvent(const SDL_KeyboardEvent &key)
{
    s_key_pushed.at(key.keysym.scancode) = false;

    Vec2 mouse_pos = getMousePos();
    Map &map = data.map;

    auto key_sym = key.keysym.sym;
    if (key_sym == SDLK_f)
    {
        m_draw_flowfield = !m_draw_flowfield;
    }
    if (key_sym == SDLK_y || key_sym == SDLK_x)
    {
        m_map_edit.fixed_movement = false;
    }
    if (key_sym == SDLK_c)
    {
        pathfinding::clearFlowfieldTargets(m_selected_flowfield_id);
    }

    if (key_sym == SDLK_q && s_left_button_held)
    {
        m_edge_tiles = extractEdgeTiles(data.map, tileCoordAt(mouse_pos), 1u);
    }

    if (key_sym == SDLK_b)
    {
        if (m_selected_building_type == BuildingType::Count)
        {
            return;
        }
        Vec2 mouse_pos = getMousePos();
        TileCoord mouse_coord = tileCoordAt(mouse_pos);
        TileCoord brush_lower_left = {
            std::clamp(mouse_coord.x, m_map_edit.rect_size.x / 2u, data.map.map_size.x),
            std::clamp(mouse_coord.y, m_map_edit.rect_size.y / 2u, data.map.map_size.y)};
        brush_lower_left -= m_map_edit.rect_size / 2u;

        MapSlot new_slot;
        new_slot.grid_pos = brush_lower_left;
        new_slot.grid_size = agents::g_buildings_common.at(m_selected_building_type).grid_size;
        new_slot.building_type = m_selected_building_type;
        new_slot.agent_data = makeDefaultAgent(agents::g_buildings_common.at(m_selected_building_type).agent_type, m_team_id_selected);
        m_selected_map_slot_id = data.map_slots.size();
        data.map_slots.push_back(new_slot);
    }
    if (key_sym == SDLK_g)
    {
    }
    if (key_sym == SDLK_e)
    {
        data.map = smoothWorld(data.map);
        extractEdgesAndInitializeHeight(data.map);
        createBorders();
        // showEdgeTiles(data.map);
    }
    if (key_sym == SDLK_r && ((key.keysym.mod & KMOD_CTRL) != 0))
    {
        render::recompileShaders();
        pathfinding::recompileShaders();
        agents::recompileShaders();
        // data.map = smoothSolidWalls(data.map);
        // createBorders();
        // showEdgeTiles(data.map);
    }
    if (key_sym == SDLK_t)
    {
        // data.map = smoothSolidWalls2(data.map);
        // createBorders();
        // showEdgeTiles(data.map);
    }
    if (key_sym == SDLK_s && ((key.keysym.mod & KMOD_CTRL) != 0))
    {
        nlohmann::json exported_data = exportGameData(data, m_game_savefile_name + ".dat");
        std::ofstream save_file(s_save_dir / std::string{m_game_savefile_name + ".gamedat"});
        save_file << exported_data.dump();
        save_file.close();
    }
    if (key_sym == SDLK_l && ((key.keysym.mod & KMOD_CTRL) != 0))
    {
    }
}

void EditorScreen::moveCamera(float dt)
{
    bool m_left_move = s_key_pushed[SDL_Scancode::SDL_SCANCODE_LEFT];
    bool m_right_move = s_key_pushed[SDL_Scancode::SDL_SCANCODE_RIGHT];
    bool m_up_move = s_key_pushed[SDL_Scancode::SDL_SCANCODE_UP];
    bool m_down_move = s_key_pushed[SDL_Scancode::SDL_SCANCODE_DOWN];

    //! move camera
    utils::Vector2i mouse_screen_pos = m_window.getMouseInScreen();
    SDL_Window *window = SDL_GetMouseFocus();
    if (window)
    {
        //! if window is focused we can move the camera
        Vec2 old_cam_pos = m_camera.getPostition();
        Vec2 cam_scale = m_camera.getView().getScale();
        Vec2 camera_displacement = {m_camera.getView().getSize().x / (TILE_DIM * 10.f) * (10.f * TILE_DIM) * dt,
                                    m_camera.getView().getSize().y / (TILE_DIM * 10.f) * (10.f * TILE_DIM) * dt};
        Vec2 new_pos = old_cam_pos;
        Vec2 disp = {0, 0};
        if (mouse_screen_pos.x <= 5 || m_left_move)
        {
            disp = Vec2{-camera_displacement.x, 0.f};
        }
        if (mouse_screen_pos.x >= m_window.getTargetSize().x - 5 || m_right_move)
        {
            disp = Vec2{+camera_displacement.x, 0.f};
        }
        if (mouse_screen_pos.y <= 5 || m_up_move)
        {
            disp = Vec2{0.f, +camera_displacement.y};
        }
        if (mouse_screen_pos.y >= m_window.getTargetSize().y - 5 || m_down_move)
        {
            disp = Vec2{0.f, -camera_displacement.y};
        }
        m_camera.setPostition(old_cam_pos + disp);
        m_camera3.move(glm::vec3(disp.x, disp.y, 0.f));
    }
    float threshold = 16. * TILE_DIM;
    clampCameraPosInRect(m_camera, Rectf{-threshold, -threshold,
                                         data.map.dim().x + 2.f * threshold, data.map.dim().y + 2.f * threshold});
}

void EditorScreen::update(float dt)
{
    m_scheduler.update(dt);
    moveCamera(dt);

    m_ui.applyLayout(dt);

    Vec2 mouse_pos = getMousePos();
    TileCoord mouse_coord = tileCoordAt(mouse_pos);

    updateSpawnWaveEventDrag(mouse_pos);

    if (m_event_pos_selecting && m_selected_event_index != NULL_EVENT_INDEX && s_left_button_held &&
        !m_dragging_spawn_wave_event)
    {
        data.events.at(m_selected_event_index).icon_position = mouse_pos;
    }

    Map &map = data.map;
    TileCoord brush_lower_left = {
        std::clamp(mouse_coord.x, m_map_edit.rect_size.x / 2u, data.map.map_size.x),
        std::clamp(mouse_coord.y, m_map_edit.rect_size.y / 2u, data.map.map_size.y)};
    brush_lower_left -= m_map_edit.rect_size / 2u;

    if (s_key_pushed[SDL_SCANCODE_P] && s_left_button_held)
    {
        makePlatform(map, brush_lower_left, m_selected_platform_dir);
        render::constructGround(map);
    }

    if (s_key_pushed[SDL_SCANCODE_T] && s_left_button_held)
    {
        if (s_key_pushed[SDL_SCANCODE_LSHIFT])
        {
            pathfinding::eraseFlowfieldTarget(mouse_coord, m_selected_flowfield_id);
        }
        else
        {
            pathfinding::insertFlowfieldTarget(mouse_coord, m_selected_flowfield_id);
        }
    }
    if (s_key_pushed[SDL_Scancode::SDL_SCANCODE_V] && s_left_button_held)
    {
        auto make_non_navigable = [](Map &map, TileCoord coord)
        {
            bool holds_shift = s_key_pushed[SDL_Scancode::SDL_SCANCODE_LSHIFT];
            if (holds_shift)
            {
                map[coord].navigable &= ~((1u << TILE_BLOCKS_FLOWFIELD_BIT_OFFSET));
            }
            else
            {
                map[coord].navigable |= (1u << TILE_BLOCKS_FLOWFIELD_BIT_OFFSET);
            }
        };
        forEachInRect(data.map, brush_lower_left, m_map_edit.rect_size, make_non_navigable);
        render::updateTileMapOnGpu(data.map);
    }

    if (m_selected_event_index != NULL_EVENT_INDEX && !m_dragging_spawn_wave_event)
    {
        //! add tiles to event if the type is suitable
        auto event_visitor = [=, this](auto &&event_data)
        {
            using T = std::decay_t<decltype(event_data)>;
            if constexpr (std::is_same_v<T, SpawnEnemiesEvent>)
            {
                std::vector<TileCoord> &event_tile_coords = event_data.tile_coords;
                auto it = std::find_if(begin(event_tile_coords), end(event_tile_coords), [=](TileCoord coord)
                                       { return coord == mouse_coord; });
                if (it == end(event_tile_coords) && s_left_button_held)
                {
                    if (event_tile_coords.empty())
                    {
                        data.events.at(m_selected_event_index).icon_position = centerPos(mouse_coord);
                    }
                    event_tile_coords.push_back(mouse_coord);
                }
                if (it != end(event_tile_coords) && s_right_button_held)
                {
                    event_tile_coords.erase(it);
                }
            }
            if constexpr (std::is_same_v<T, ChangeFlowfieldTargetsEvent>)
            {
                m_selected_flowfield_id = event_data.flowfield_id;

                bool changed = false;
                std::vector<TileCoord> &event_tile_coords = event_data.flowfield_target_coords;
                auto it = std::find_if(begin(event_tile_coords), end(event_tile_coords), [=](TileCoord coord)
                                       { return coord == mouse_coord; });
                if (it == end(event_tile_coords) && s_left_button_held)
                {
                    event_tile_coords.push_back(mouse_coord);
                    changed = true;
                }
                if (it != end(event_tile_coords) && s_right_button_held)
                {
                    event_tile_coords.erase(it);
                    changed = true;
                }
                if (changed)
                {
                    pathfinding::clearFlowfieldTargets(event_data.flowfield_id);
                    for (TileCoord c : event_data.flowfield_target_coords)
                    {
                        pathfinding::insertFlowfieldTarget(c, event_data.flowfield_id);
                    }
                }
            }
        };
        if (m_control_state == ControlState::Event)
        {
            std::visit(event_visitor, data.events.at(m_selected_event_index).data);
        }
    }

    //! erase
    if (s_key_pushed[SDL_Scancode::SDL_SCANCODE_D])
    {
        //! building
        std::vector<AgentId> to_erase;
        auto erase_building = [&, this](Map &map, TileCoord coord)
        {
            if (!map.contains(coord))
            {
                return;
            }
            uint32_t building_id = agents::g_units.findBuildingAt(coord);
            if (building_id != NULL_AGENT_ID)
            {
                to_erase.push_back(building_id);
            }
        };
        forEachInRect(data.map, brush_lower_left, m_map_edit.rect_size, erase_building);

        auto erase_tile = [=, this](Map &map, TileCoord coord)
        {
            if (!map.contains(coord))
            {
                return;
            }
            map.setTileAt(coord, Tile{TileType::None, TileDir::Center});
        };
        forEachInRect(data.map, brush_lower_left, m_map_edit.rect_size, erase_tile);
    }

    m_map_edit.brush_on = s_key_pushed[SDL_Scancode::SDL_SCANCODE_W];
    if (m_map_edit.brush_on)
    {
        auto erase_tile = [=, this](Map &map, TileCoord coord)
        {
            map.setTileAt(coord, Tile{TileType::Rock, TileDir::Center});
        };
        forEachInRect(data.map, brush_lower_left, m_map_edit.rect_size, erase_tile);
    }

    //! move map slot if holding left mouse
    if (m_selected_map_slot_id < data.map_slots.size() && s_left_button_held)
    {
        MapSlot &slot = data.map_slots.at(m_selected_map_slot_id);
        TileCoord slot_size = slot.grid_size;
        TileCoord slot_lower_left = {
            std::clamp(mouse_coord.x, slot_size.x / 2u, data.map.map_size.x - slot_size.x),
            std::clamp(mouse_coord.y, slot_size.y / 2u, data.map.map_size.y - slot_size.y)};
        slot_lower_left -= slot_size / 2u;
        slot.grid_pos = slot_lower_left;
    }

    pathfinding::update();
    data.map.updateOnGpu();
    render::updateTileMapOnGpu(data.map);
}

static void drawArrow(Renderer &canvas, Vec2 pos, Vec2 dir, Vec2 size, float shaft_length, Color color)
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

void EditorScreen::drawMapGrid(Renderer &window)
{
    Map &map = data.map;
    //! draw map edge

    //! draw grid
    RectangleSimple line;
    line.m_color = Color{0.7, 0.7, 0.7, 0.5};
    //! horizontal lines
    for (int ix = 0; ix <= map.map_size.x; ++ix)
    {
        bool is_edge = ix == 0 || ix == map.map_size.x;
        float width = is_edge ? TILE_DIM / 10.f : TILE_DIM / 40.f;

        line.m_color = is_edge ? Color{1, 1, 1, 1} : Color{0.7, 0.7, 0.7, 0.5};
        line.setPosition(ix * TILE_DIM, map.map_size.y * TILE_DIM / 2.f);
        line.setScale(width, map.map_size.y * TILE_DIM / 2.f);
        window.drawBatched(line, TextureArray{}, &m_assets.shaders.getShader(ShaderId::SmoothLine));
    }
    //! vertical lines
    line.setRotation(std::numbers::pi_v<float> / 2.f);
    for (int iy = 0; iy <= map.map_size.y; ++iy)
    {
        bool is_edge = iy == 0 || iy == map.map_size.y;
        float width = is_edge ? TILE_DIM / 10.f : TILE_DIM / 40.f;

        line.m_color = is_edge ? Color{1, 1, 1, 1} : Color{0.7, 0.7, 0.7, 0.5};
        line.setPosition(map.map_size.x * TILE_DIM / 2.f, iy * TILE_DIM);
        line.setScale(width, map.map_size.x * TILE_DIM / 2.f);
        window.drawBatched(line, TextureArray{}, &m_assets.shaders.getShader(ShaderId::SmoothLine));
    }
}

void EditorScreen::drawMapControlState(Renderer &window)
{
    Vec2 mouse_pos = getMousePos();
    TileCoord mouse_coord = tileCoordAt(mouse_pos);
    //! draw brush
    auto draw_tile = [&, this](const Map &map, TileCoord coord)
    {
        Vec2 rect_tile_pos = Vec2{coord} * TILE_DIM + Vec2{TILE_DIM / 2.f};
        BlurredRect rect;
        rect.pos = rect_tile_pos;
        rect.scale = TILE_DIM / 2.f;
        rect.corner_radius = 0.f;
        rect.fill_color = {0, 0.5, 0., 0.3};
        window.drawBatched(rect);
    };
    TileCoord brush_lower_left = {
        std::clamp(mouse_coord.x, m_map_edit.rect_size.x / 2u, data.map.map_size.x),
        std::clamp(mouse_coord.y, m_map_edit.rect_size.y / 2u, data.map.map_size.y)};
    brush_lower_left -= m_map_edit.rect_size / 2u;
    forEachInRect(data.map, brush_lower_left, m_map_edit.rect_size, draw_tile);
}

void EditorScreen::drawEventControlState(Renderer &window)
{
    if (m_selected_event_index == NULL_EVENT_INDEX)
    {
        return;
    }

    Vec2 mouse_pos = getMousePos();
    TileCoord mouse_coord = tileCoordAt(mouse_pos);

    //! draw mouse cursor grid tile
    BlurredRect rect;
    rect.pos = Vec2{mouse_coord} * TILE_DIM + Vec2{TILE_DIM / 2.f};
    rect.scale = TILE_DIM / 2.f;
    rect.corner_radius = 0.f;
    rect.fill_color = {0, 0.5, 0., 0.3};
    window.drawBatched(rect);

    GameplayEvent &event = data.events.at(m_selected_event_index);

    if (std::holds_alternative<ChangeFlowfieldTargetsEvent>(event.data))
    {
        const auto &enemies_event = std::get<ChangeFlowfieldTargetsEvent>(event.data);
        for (TileCoord coord : enemies_event.flowfield_target_coords)
        {
            Vec2 rect_tile_pos = Vec2{coord.x, coord.y};
            BlurredRect rect;
            rect.pos = TILE_DIM * rect_tile_pos + Vec2{TILE_DIM / 2.f};
            rect.scale = TILE_DIM / 2.f;
            rect.corner_radius = 0.f;
            rect.fill_color = {0.3, 0.5, 0.1, 0.3};
            window.drawBatched(rect);
        }
    }
}

void EditorScreen::drawSpawnWaveEvents(Renderer &window)
{
    auto draw_event = [&](std::size_t event_index, bool selected)
    {
        const GameplayEvent &event = data.events.at(event_index);
        const auto &tile_coords = std::get<SpawnEnemiesEvent>(event.data).tile_coords;
        for (TileCoord coord : tile_coords)
        {
            BlurredRect rect;
            rect.pos = Vec2{coord} * TILE_DIM + Vec2{TILE_DIM / 2.f};
            rect.scale = TILE_DIM / 2.f;
            rect.corner_radius = 0.f;
            rect.fill_color = selected ? Color{1.f, 0.65f, 0.f, 0.45f} : Color{0.1f, 0.65f, 1.f, 0.25f};
            if (selected)
            {
                rect.outline_color = {1.f, 0.9f, 0.2f, 1.f};
                rect.outline_width = TILE_DIM * 0.06f;
                rect.depth = 1.f;
            }
            window.drawBatched(rect);
        }

        BlurredRect marker;
        marker.pos = event.icon_position;
        marker.scale = TILE_DIM * 0.32f;
        marker.corner_radius = 0.5f;
        marker.fill_color = selected ? Color{1.f, 0.55f, 0.f, 0.9f} : Color{0.1f, 0.65f, 1.f, 0.75f};
        marker.outline_color = selected ? Color{1.f, 0.95f, 0.35f, 1.f} : Color{0.7f, 0.9f, 1.f, 1.f};
        marker.outline_width = TILE_DIM * 0.08f;
        marker.depth = 2.f;
        window.drawBatched(marker);
    };

    for (std::size_t event_index = 0; event_index < data.events.size(); ++event_index)
    {
        if (std::holds_alternative<SpawnEnemiesEvent>(data.events.at(event_index).data) &&
            event_index != m_selected_event_index)
        {
            draw_event(event_index, false);
        }
    }

    if (eventSelected() && std::holds_alternative<SpawnEnemiesEvent>(data.events.at(m_selected_event_index).data))
    {
        draw_event(m_selected_event_index, true);
    }
}

void EditorScreen::drawWorld(Renderer &window)
{
    Vec2 mouse_pos = getMousePos();
    TileCoord mouse_coord = tileCoordAt(mouse_pos);

    const Map &map = data.map;

    if (m_map_edit.draw_grid)
    {
        drawMapGrid(window);
    }

    switch (m_control_state)
    {
    case ControlState::Event:
    {
        drawEventControlState(window);
        break;
    }
    case ControlState::Flowfield:
    {
        break;
    }
    case ControlState::Map:
    {
        drawMapControlState(window);
        break;
    }
    default:
    {
        break;
    }
    }

    static utils::EnumeratedArray<Color, BuildingType, (uint32_t)BuildingType::Count> s_building_colors;
    s_building_colors[BuildingType::FlameTower] = Color{1, 0.4, 0};
    s_building_colors[BuildingType::Spawner] = Color{1, 1.0, 1};
    s_building_colors[BuildingType::LaserTower] = Color{0, 1, 1};
    s_building_colors[BuildingType::GunTower] = Color{0.6, 0.6, 0.6};
    s_building_colors[BuildingType::Healer] = Color{0, 0.8, 0.1};
    s_building_colors[BuildingType::FreezeTower] = Color{0, 0.0, 1};
    s_building_colors[BuildingType::MainBuilding] = Color{1, 0.2, 0.6};
    s_building_colors[BuildingType::Light] = Color{1, 1.0, 0.0};

    //! draw map slots
    for (std::size_t slot_id = 0; slot_id < data.map_slots.size(); ++slot_id)
    {
        const MapSlot &slot = data.map_slots.at(slot_id);

        auto draw_tile = [&, this](const Map &map, TileCoord coord)
        {
            BlurredRect rect;
            rect.pos = Vec2{coord} * TILE_DIM + Vec2{TILE_DIM / 2.f};
            rect.scale = TILE_DIM / 2.f;
            rect.corner_radius = 0.f;
            rect.fill_color = s_building_colors.at(slot.building_type);
            window.drawBatched(rect, TextureArray{}, &m_assets.shaders.getShader(ShaderId::RoundedRect));
        };
        forEachInRect(data.map, slot.grid_pos, slot.grid_size, draw_tile);

        Vec2 slot_center = Vec2{slot.grid_pos} * TILE_DIM + Vec2{slot.grid_size} * TILE_DIM / 2.f;
        Vec2 slot_width = Vec2{slot.grid_size} * TILE_DIM;
        Text label{m_assets.fonts.at("MoonhouseTiny").get(), std::string{enumToString(slot.building_type)}};
        Rectf bb = label.getBoundingBox();
        label.setScale(Vec2{slot_width.x / bb.width, slot_width.x / bb.width});
        label.centerAround(slot_center);
        label.m_edge_color = {0, 0, 0, 1};
        label.m_color = {0, 255, 0, 255};
        label.m_depth = 0.f;
        bb = label.getBoundingBox();
        window.drawText2(label);

        if (m_selected_map_slot_id == slot_id)
        {
            BlurredRect circle;
            circle.pos = slot_center;
            circle.scale = slot_width * 0.55f;
            circle.fill_color = Color{0.f};
            circle.outline_color = {1., 0., 0., 1.};
            circle.outline_width = circle.scale.x * 0.08f;
            circle.corner_radius = 0.5f;
            circle.depth = 1;
            window.drawBatched(circle);
        }
    }

    //! draw edge tiles for debugging
    BlurredRect tile_rect;
    tile_rect.scale = {TILE_DIM / 2.f};
    for (TileCoord tile_coord : m_edge_tiles)
    {
        tile_rect.pos = Vec2{tile_coord} * TILE_DIM + Vec2{TILE_DIM / 2.f};
        tile_rect.fill_color = Color{0.5, 0.4, 0.0, 0.7};
        m_window.drawBatched(tile_rect);
    }
    for (auto [tile_coord, tile] : m_edge_tiles2)
    {
        tile_rect.pos = Vec2{tile_coord} * TILE_DIM + Vec2{TILE_DIM / 2.f};
        tile_rect.fill_color = Color{0.0, 1.0, 0.0, 0.7};
        tile_rect.depth = 0;
        m_window.drawBatched(tile_rect);
    }
    drawSpawnWaveEvents(window);
    window.drawAll(m_camera3.viewProjection());

    //! draw border
    m_layers.getCanvas("Bloom").getTarget().bind();
    if (m_border_vertices_vao.getHandle() != 0)
    {
        m_assets.shaders.getShader(ShaderId::Border).setUniform("u_thickness", m_border_properties.shader_width);
        m_assets.shaders.getShader(ShaderId::Border).setUniform("u_antialias", m_border_properties.smooth_width);
        m_assets.shaders.getShader(ShaderId::Border).setUniform("u_color", m_border_properties.color);
        m_assets.shaders.getShader(ShaderId::Border).setUniform("u_center_color", m_border_properties.color);
        m_assets.shaders.getShader(ShaderId::Border).setUniform("u_view_projection", m_camera3.viewProjection());
        m_assets.shaders.getShader(ShaderId::Border).use();
        m_border_vertices_vao.bind();
        glDrawArrays(GL_TRIANGLES, 0, m_border_vertices_vbo.size() / sizeof(Vertex));
    }
    m_layers.drawInto(m_window, m_camera3.viewProjection());
}

void EditorScreen::draw(Renderer &window)
{
    window.m_view = window.getDefaultView();
    auto win_size = window.getTargetSize();

    //! draw transparent background;
    RectangleSimple background(m_background_color);
    background.setPosition(win_size / 2.f);
    background.setScale(win_size);
    window.drawRectangle(background);
    window.drawAll(m_camera3.viewProjection());

    //! draw Map
    float max_caster_height = 10.f * TILE_DIM;
    Vec2 camera_size = m_camera.getView().getSize();
    float r = glm::length(glm::vec2(camera_size.x, camera_size.y)) + max_caster_height;
    float dist = m_light_dist_factor * r;
    glm::vec3 light_target = glm::vec3(data.map.center().x, data.map.center().y, 0.f);
    glm::vec3 light_pos = light_target - glm::normalize(m_light_dir) * dist;
    glm::mat4 light_proj = glm::ortho(-r, r, -r, r, 0.f, 2.1f * dist);
    glm::mat4 light_view = glm::lookAt(light_pos, light_target, glm::vec3(0.f, 0.f, 1.f));
    glm::mat4 light_vp = light_proj * light_view;

    Color old_color = render::g_wall_color;
    render::drawGround(m_window.getTarget(), m_assets, m_camera3.viewProjection(), light_vp);
    // render::renderMap(data.map,
    //                   Rectf{m_camera.getPostition().x - m_camera.getView().getScale().x,
    //                         m_camera.getPostition().y - m_camera.getView().getScale().y,
    //                         m_camera.getView().getSize().x,
    //                         m_camera.getView().getSize().y},
    //                   m_window,
    //                   m_assets,
    //                   m_camera3.viewProjection(),
    //                   light_vp);
    // render::g_wall_color = {0, 0.3, 0.7, 1.};
    // render::drawTilesEditor(data.map,
    //                         Rectf{m_camera.getPostition().x - m_camera.getView().getScale().x,
    //                               m_camera.getPostition().y - m_camera.getView().getScale().y,
    //                               m_camera.getView().getSize().x,
    //                               m_camera.getView().getSize().y},
    //                         m_window,
    //                         m_assets,
    //                         m_camera3.viewProjection());
    render::g_wall_color = old_color;

    if (m_draw_flowfield)
    {
        pathfinding::draw(m_window, m_camera3.viewProjection(), m_selected_flowfield_id);
    }

    window.m_view = m_camera.getView();
    m_layers.clearAllLayers();
    m_layers.setView(window.m_view);
    // m_layers.drawInto(window)

    drawWorld(window);
    window.drawAll(m_camera3.viewProjection());

    auto old_view = m_window.m_view;
    m_window.m_view = m_window.getDefaultView();
    ui::DrawParams params = {.canvas = m_window, .assets = m_assets, .win_size = m_window.getTargetSize()};
    m_ui.drawRecursion(m_window, params);
    m_window.drawAll();
    m_window.m_view = old_view;

    //! imgui
    s_ui_key_registry.clear();
    drawImGuiUI();
};

void EditorScreen::makeUI()
{
    struct BuildingsUIData
    {
        BuildingType index;
        Text name;
        SpriteDrawable sprite;
    };
    auto draw_text = [this](const ui::UIElement &el, ui::DrawParams &params)
    {
        auto data = *(BuildingsUIData *)el.content;
        Text text = data.name;
        text.centerAround(el.getCenter());
        params.canvas.drawText2(text);
    };
    auto draw_icon = [this](const ui::UIElement &el, ui::DrawParams &params)
    {
        auto data = *(BuildingsUIData *)el.content;
        SpriteDrawable icon = data.sprite;
        icon.trans = el.getCenter();
        icon.scale = el.getContentSize() / 2.f;
        icon.depth = params.depth;
        TextureArray textures = {m_assets.atlases.getTexture(TextureId::GameThings).getHandle(), 0};
        params.canvas.drawBatched(icon, textures);
    };
    auto draw_icon_border = [this](const ui::UIElement &el, ui::DrawParams &params)
    {
        auto data = *(BuildingsUIData *)el.content;
        BlurredRect rect;
        rect.pos = el.getCenter();
        rect.scale = el.size / 2.f;
        rect.depth = params.depth + 2.f;
        rect.fill_color = Color{0.f};
        rect.outline_color = Color{1., 0., 1., 1.f};
        rect.outline_width = data.index == m_selected_building_type ? el.getContentHeight() / 8.f : 0.f;
        params.canvas.drawBatched(rect);
    };

    Font *ui_font = m_assets.fonts.at("MoonhouseTiny").get();
    static std::array s_buildings_ui_data = {
        BuildingsUIData{BuildingType::Wall, Text{ui_font, "Wall"}, m_assets.atlases.getSpriteDrawable("Station")},
        BuildingsUIData{BuildingType::GunTower, Text{ui_font, "Gun"}, m_assets.atlases.getSpriteDrawable("LaserGun")},
        BuildingsUIData{BuildingType::FlameTower, Text{ui_font, "Flame"}, m_assets.atlases.getSpriteDrawable("LaserGun")},
        BuildingsUIData{BuildingType::LaserTower, Text{ui_font, "Laser"}, m_assets.atlases.getSpriteDrawable("LaserGun")},
        BuildingsUIData{BuildingType::FreezeTower, Text{ui_font, "Freeze"}, m_assets.atlases.getSpriteDrawable("LaserGun")},
        BuildingsUIData{BuildingType::Healer, Text{ui_font, "Repair"}, m_assets.atlases.getSpriteDrawable("LaserGun")},
        BuildingsUIData{BuildingType::MainBuilding, Text{ui_font, "Main"}, m_assets.atlases.getSpriteDrawable("LaserGun")},
        BuildingsUIData{BuildingType::Light, Text{ui_font, "Light"}, m_assets.atlases.getSpriteDrawable("LaserGun")},
        BuildingsUIData{BuildingType::Spawner, Text{ui_font, "Spanwer"}, m_assets.atlases.getSpriteDrawable("LaserGun")},
    };

    auto [buildings_bar, buildings_bar_id] = m_ui.addElementToBack2(0);
    buildings_bar.layout.direction = ui::LayoutDirection::Column;
    buildings_bar.layout.arrangement = ui::Arrangement::Back;
    buildings_bar.layout.alignment = ui::Alignment::Center;
    buildings_bar.size_strategy_x = 200.f;
    buildings_bar.size_strategy_y = ui::ParentHeightRatio{0.8f};
    buildings_bar.position = ui::ParentAnchor{ui::AnchorPosition::CenterRight};
    buildings_bar.padding = {20, 20};

    constexpr int COLS_COUNT = 2;
    int ui_id = 0;
    ui::UIElementId row_id;
    for (BuildingsUIData &data : s_buildings_ui_data)
    {
        uint col = ui_id % COLS_COUNT;
        uint row = ui_id / COLS_COUNT;
        ui_id++;
        if (col == 0)
        {
            row_id = m_ui.addElementToBack(buildings_bar_id);
            ui::UIElement &row = m_ui.get(row_id);
            row.layout.direction = ui::LayoutDirection::Row;
            row.layout.arrangement = ui::Arrangement::Center;
            row.size_strategy_x = ui::ParentWidthRatio{1.0f};
            row.size_strategy_y = ui::ParentHeightRatio{1.0f / s_buildings_ui_data.size()};
            row.layout.margin = {0.f};
        }

        auto [holder, holder_id] = m_ui.addElementToBack2(row_id);
        holder.layout.direction = ui::LayoutDirection::Column;
        holder.layout.arrangement = ui::Arrangement::Front;
        holder.layout.margin = 10.f;
        holder.size_strategy_x = ui::ForceAspect{1.f};
        holder.size_strategy_y = ui::ParentHeightRatio{0.98f};
        holder.content = &data;
        holder.draw = draw_icon_border;
        holder.padding = {10.f};
        auto on_tower_ui_clicked = [this, &data](Vec2 click_pos)
        {
            m_selected_building_type = data.index;
        };
        m_ui.addClickCallback(holder_id, on_tower_ui_clicked);

        // auto [price, price_id] = m_ui.addElementToBack2(holder_id);
        auto [icon, icon_id] = m_ui.addElementToBack2(holder_id);
        auto [label, label_id] = m_ui.addElementToBack2(holder_id);
        icon.size_strategy_x = ui::ParentWidthRatio{1.f};
        icon.size_strategy_y = ui::ParentHeightRatio{0.8f};
        icon.draw = draw_icon;
        icon.content = &data;

        label.size_strategy_x = ui::ParentWidthRatio{1.f};
        label.size_strategy_y = ui::ParentHeightRatio{0.2f};
        label.content = &data;
        label.draw = draw_text;
    }
}

void EditorScreen::drawImGuiUI()
{
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL2_NewFrame();
    ImGui::NewFrame();

    auto drawFileUI = [this]()
    {
        ImGui::InputText("Save Filename", &m_game_savefile_name);

        fs::path savefile_path = s_save_dir / (m_game_savefile_name + ".gamedat");
        bool selected_file_exists = fs::exists(savefile_path);
        if (selected_file_exists && ImGui::Button("Load File"))
        {
            nlohmann::json savefile_data = utils::loadJson(savefile_path.c_str());
            data = importGameData(savefile_data);
            resetCameraToMap();
        }
        std::vector<fs::path> save_files = readFilesFromDirectory(s_save_dir, ".gamedat");

        if (ImGui::BeginListBox("Save Files"))
        {
            for (fs::path &path : save_files)
            {
                bool is_selected = path.filename().string() == std::string{m_game_savefile_name + ".gamedat"};
                if (ImGui::Selectable(path.filename().c_str(), is_selected))
                {
                    m_game_savefile_name = path.filename().string();
                    m_game_savefile_path = path;
                }
                if (is_selected)
                {
                    ImGui::SetItemDefaultFocus();
                }
            }
            ImGui::EndListBox();
        }

        if (ImGui::Button("Resume"))
        {
            m_messenger.send(StateChangeEvent{ResumeStateEvent{}});
        }
        ImGui::SameLine();
        if (ImGui::Button("Menu"))
        {
            m_messenger.send(StateChangeEvent{SelectGameStateEvent{}});
        }

        ImGui::SameLine();
        bool savefile_exists = fs::exists(m_game_savefile_path);
        if (savefile_exists && ImGui::Button("Play"))
        {
            m_messenger.send(StateChangeEvent{StartGameStateEvent{m_game_savefile_path}});
        }
    };

    auto drawEventsUI = [this]()
    {
        ImGui::Text("Events");
        bool value_changed = false;

        static bool s_selecting_event = false;
        if (!s_selecting_event && ImGui::Button("New Event"))
        {
            s_selecting_event = true;
            m_control_state = ControlState::Event;
        }
        if (eventSelected())
        {
            ImGui::SameLine();
            if (ImGui::Button("Delete"))
            {
                data.events.erase(begin(data.events) + m_selected_event_index);
            }
        }

        if (s_selecting_event && ImGui::BeginListBox("Event Type"))
        {
            for (std::size_t i = 0; i < std::variant_size_v<GameplayEventData>; i++)
            {
                bool is_selected = m_selected_gameplay_event_type_index == i;
                if (ImGui::Selectable(GAME_EVENT_NAMES[i], &is_selected))
                {
                    m_selected_gameplay_event_type_index = i;
                    GameplayEvent new_event;
                    new_event.data = variantFromIndex<GameplayEventData>(i);
                    if (std::holds_alternative<SpawnEnemiesEvent>(new_event.data))
                    {
                        new_event.icon_position = getMousePos();
                    }
                    m_selected_event_index = data.events.size();
                    data.events.push_back(new_event);
                }
                else
                {
                    ImGui::SetItemDefaultFocus();
                }
            }
            ImGui::EndListBox();
        }
        bool event_clicked = false;
        if (ImGui::BeginListBox("Selected Event"))
        {
            std::array<std::size_t, std::variant_size_v<GameplayEventData>> event_counts;
            event_counts.fill(0lu);
            for (std::size_t i = 0; i < data.events.size(); i++)
            {
                GameplayEvent &event = data.events.at(i);
                std::size_t event_type_index = event.data.index();
                bool is_selected = m_selected_event_index == i;

                std::string name = std::string{GAME_EVENT_NAMES[event_type_index]} +
                                   "_" +
                                   std::to_string(event_counts[event_type_index]);
                event_counts[event_type_index]++;
                if (ImGui::Selectable(name.c_str(), &is_selected))
                {
                    m_selected_event_index = i;
                    event_clicked = true;
                }
                else
                {
                    ImGui::SetItemDefaultFocus();
                }
            }
            ImGui::EndListBox();
        }

        if (ImGui::Button("Select Icon Pos"))
        {
            m_event_pos_selecting = true;
        }

        auto event_visitor = [&](auto &&event_data)
        {
            using T = std::decay_t<decltype(event_data)>;
            if constexpr (std::is_same_v<T, SpawnEnemiesEvent>)
            {
                if (event_clicked)
                {
                    m_control_state = ControlState::Event;
                }
                if (m_control_state == ControlState::Event)
                {
                    ImGui::Text("Click on Map to add spawn tiles");
                }
                if (m_control_state != ControlState::Event && ImGui::Button("Change Tiles"))
                {
                    m_control_state = ControlState::Event;
                }
                if (m_control_state == ControlState::Event && ImGui::Button("Clear Selected Tiles"))
                {
                    m_selected_tile_ids.clear();
                }
            }
            if constexpr (std::is_same_v<T, ChangeFlowfieldTargetsEvent>)
            {
                if (event_clicked)
                {
                    m_control_state = ControlState::Event;
                    pathfinding::clearFlowfieldTargets(event_data.flowfield_id);
                    for (TileCoord c : event_data.flowfield_target_coords)
                    {
                        pathfinding::insertFlowfieldTarget(c, event_data.flowfield_id);
                    }
                }
            }
            drawUI(event_data);
        };
        if (eventSelected())
        {
            ImGui::InputInt("Time Stamp", (int *)&data.events.at(m_selected_event_index).time_stamp);
            std::visit(event_visitor, data.events.at(m_selected_event_index).data);
        }
    };

    auto drawMapUI = [this]()
    {
        ImGui::Text("Map");
        bool value_changed = false;

        value_changed |= ImGui::Checkbox("Show Flowfield", &m_draw_flowfield);
        value_changed |= ImGui::SliderInt("Flowfield Id", &m_selected_flowfield_id, 0, MAX_FLOWFIELDS_COUNT - 1);
        ImGui::NewLine();

        static bool s_generating_rangom_map = false;
        if (ImGui::Button("New Random Map"))
        {
            s_generating_rangom_map = true;
        }
        if (s_generating_rangom_map)
        {
            value_changed |= ImGui::InputFloat("Cave Size", &world_gen::g_world_gen_properties.cave_size);
            value_changed |= ImGui::InputFloat("Threshold", &world_gen::g_world_gen_properties.threshold);
            value_changed |= ImGui::InputFloat("Shadow Offset", &render::g_drop_shadow_offset);
            value_changed |= ImGui::InputFloat("Shadow Color Factor", &render::g_shadow_color_factor);
            if (ImGui::Button("Generate"))
            {
                data.map = generateNewMap(data.map.map_size);
                data.map = smoothWorld(data.map);
                extractEdgesAndInitializeHeight(data.map);
                createBorders();
                data.map.updateOnGpu();
            }
        }

        ImGui::Text("Brush");
        ImGui::InputInt2("Brush Size", (int *)&m_map_edit.rect_size.x);
        if (ImGui::Checkbox("Fixed Movement", &m_map_edit.fixed_movement))
        {
        }
        if (m_map_edit.fixed_movement)
        {
            ImGui::InputFloat2("Fixed Dir", &m_map_edit.fixed_movement_dir.x);
        }

        if (ImGui::InputInt2("Map Size", (int *)&m_selected_map_size.x))
        {
            m_selected_map_size.x = std::clamp(m_selected_map_size.x, 1u, CHUNKS_IN_MAP_COUNT);
            m_selected_map_size.y = std::clamp(m_selected_map_size.y, 1u, CHUNKS_IN_MAP_COUNT);
        }
        drawAlertButton("Change Map Size", "Do you really want to change map size?", [this]()
                        {
                            data.map.map_size = CHUNK_SIZE * m_selected_map_size;
                            agents::onMapSizeChanged(data.map.map_size);
                            render::onMapSizeChanged(data.map.map_size);
                            pathfinding::onMapSizeChanged(data.map.map_size);
                            render::updateTileMapOnGpu(data.map);
                            data.map.updateOnGpu(); }, [this]() {});
        drawAlertButton("Clear Map", "Do you really want to clear the map?", [this]()
                        { clearMap(); }, [this]() {});
    };

    auto drawBuildingUI = [this]()
    {
        ImGui::Text("Building");
        bool team_changed = false;
        if (ImGui::RadioButton("Player", m_team_id_selected == 0u))
        {
            m_team_id_selected = 0u;
            team_changed = true;
        }
        ImGui::SameLine();
        if (ImGui::RadioButton("AI 1", m_team_id_selected == 1u))
        {
            m_team_id_selected = 1u;
            team_changed = true;
        }
        ImGui::SameLine();
        if (ImGui::RadioButton("AI 2", m_team_id_selected == 2u))
        {
            m_team_id_selected = 2u;
            team_changed = true;
        }

        bool value_changed = false;
        if (m_selected_map_slot_id >= data.map_slots.size())
        {
            return;
        }

        MapSlot &slot = data.map_slots.at(m_selected_map_slot_id);
        value_changed |= drawUI(slot.agent_data);
        if (team_changed)
        {
            slot.agent_data.team_id = m_team_id_selected;
        }
    };
    auto drawSpawnerUI = [this]()
    {
        ImGui::Text("Spawner");
        bool value_changed = false;
        if (m_selected_map_slot_id >= data.map_slots.size())
        {
            return;
        }

        MapSlot &slot = data.map_slots.at(m_selected_map_slot_id);
        value_changed |= drawUI(slot.agent_data);
        if (m_selected_building_type == BuildingType::Spawner)
        {
            value_changed |= drawUI(slot.spawner_data);

            std::vector<SpawnerTemplate> &spawners = slot.spawner_data.spawners;

            if (ImGui::Button("Add Spawner Component"))
            {
                spawners.push_back(SpawnerTemplate{});
            }
            int spawner_components_count = (int)spawners.size();
            if (spawner_components_count > 0)
            {
                if (ImGui::InputInt("Spawner Id", &m_selected_spawner_id))
                {
                    m_selected_spawner_id = std::clamp(m_selected_spawner_id, 0, spawner_components_count - 1);
                }
                ImGui::SameLine();
                ImGui::Text("Spawners Count, %d", spawner_components_count);

                drawUI(spawners.at(m_selected_spawner_id));

                if (ImGui::Button("Erase Component"))
                {
                    spawners.erase(begin(spawners) + m_selected_spawner_id);
                }
            }
        }
    };

    struct UIWindowState
    {
        const char *name;
        bool is_open = false;
        ImVec2 position;
        ImVec2 size;
        void (*on_click)(EditorScreen &) = nullptr;
        std::function<void()> draw;
    };
    static std::array s_windows = {
        UIWindowState{
            .name = "File",
            .draw = drawFileUI,
        },
        UIWindowState{
            .name = "Map",
            .draw = drawMapUI,
        },
        UIWindowState{
            .name = "Events",
            .draw = drawEventsUI,
        },
        UIWindowState{
            .name = "Buildings",
            .draw = drawBuildingUI,
        },
        UIWindowState{
            .name = "Spawner",
            .draw = drawSpawnerUI,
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
                if (!window_state.on_click)
                {

                    window_state.is_open = !window_state.is_open;
                }
                else
                {
                    window_state.on_click(*this);
                }
            }
            ImGui::SameLine();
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
                window_state.draw();
            }
            int height = ImGui::GetWindowSize().y;
            ImGui::End();

            window_pos.y += height;
        }
    }

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void EditorScreen::activate()
{
}

std::size_t EditorScreen::selectMapSlot(Vec2 pos)
{
    //! selects clicked map slot and changes control state if succesfull
    TileCoord mouse_coord = tileCoordAt(pos);

    std::size_t slot_id = 0;
    for (const MapSlot &slot : data.map_slots)
    {
        auto is_in_slot = [=](const Map &map, TileCoord coord)
        { return coord == mouse_coord; };

        if (oneOfInRect(data.map, slot.grid_pos, slot.grid_size, is_in_slot))
        {
            m_selected_building_type = slot.building_type;
            m_control_state = ControlState::Map;
            return slot_id;
        }

        slot_id++;
    }
    return NULL_MAP_SLOT;
}

void EditorScreen::clearMap()
{
    std::for_each(begin(data.map.chunks), end(data.map.chunks), [](MapChunk &chunk)
                  { chunk.tiles.fill({TileType::None, TileDir::Center}); });
    data.map.updateOnGpu();
}

Vec2 EditorScreen::getMousePos() const
{
    Vec2 mouse_pos = m_window.getMouseInWorld();
    if (m_3d)
    {
        utils::Vector2i mouse_screen = m_window.getMouseInScreen();
        Vec2 mouse_norm = {(float)(mouse_screen.x) / m_window.getTargetSize().x,
                           1.f - (float)(mouse_screen.y) / m_window.getTargetSize().y};
        auto hit_point = m_camera3.groundHit(mouse_screen.x, mouse_screen.y);
        if (hit_point.has_value())
        {
            mouse_pos = {hit_point.value().x, hit_point.value().y};
        }
    }
    if (m_map_edit.fixed_movement)
    {
        //! project mouse pos on fixed axis?
        Vec2 dir = m_map_edit.fixed_movement_dir;
        Vec2 start_pos = m_map_edit.fixed_movement_start_pos;
        mouse_pos = start_pos + utils::dot(dir, mouse_pos - start_pos) * dir / utils::dot(dir, dir);
    }
    return mouse_pos;
}

bool EditorScreen::eventSelected()
{
    return m_selected_event_index < data.events.size();
}

void EditorScreen::showEdgeTiles(Map &map)
{
    m_edge_tiles.clear();
    m_edge_tiles2.clear();
    forEachTile(data.map, [this](Map &map, TileCoord coord)
                {
        if(isSolid(map.tileAt(coord)))
        {
            m_edge_tiles.push_back(coord);
        }
        if(map.tileAt(coord).dir != TileDir::Center)
        {
            m_edge_tiles2.push_back({coord, map.tileAt(coord)});
        } });
}
void EditorScreen::extractEdgesAndInitializeHeight(Map &map)
{
    auto set_tile_height = [&](Map &map, TileCoord coord)
    {
        if (map.tileAt(coord).type == TileType::Rock)
        {
            map.tileAt(coord).height = 2;
        }
        else
        {
            map.tileAt(coord).height = 0;
        }
    };
    forEachTile(map, set_tile_height);

    auto edge_tiles = extractAllEdgeTiles(map, 1u);
    auto set_edge_tile_navigability = [&](TileCoord coord)
    {
        Tile &tile = map.tileAt(coord);
        if (tile.dir == TileDir::Center)
        {
            tile.navigable = (1u << TILE_IS_SOLID_BIT_OFFSET) |
                             (1u << TILE_BLOCKS_FLOWFIELD_BIT_OFFSET) |
                             (1u << TILE_BLOCKS_UNITS_BIT_OFFSET);
        }
        else
        {
            tile.navigable = 0u;
            TileCoord n_up = {coord.x, coord.y + 1u};
            TileCoord n_down = {coord.x, coord.y - 1u};
            TileCoord n_left = {coord.x - 1u, coord.y};
            TileCoord n_right = {coord.x + 1u, coord.y};
            auto is_not_navigable = [&](TileCoord coord)
            {
                bool not_navigable = map.contains(coord) &&
                                     map.tileAt(coord).type == TileType::Rock &&
                                     map.tileAt(coord).dir == TileDir::Center;
                if (not_navigable)
                {
                    return (1u << TILE_IS_SOLID_BIT_OFFSET) | (1u << TILE_BLOCKS_FLOWFIELD_BIT_OFFSET) | (1u << TILE_BLOCKS_UNITS_BIT_OFFSET);
                }
                return 0u;
            };
            map.tileAt(n_up).navigable = is_not_navigable(n_up);
            map.tileAt(n_down).navigable = is_not_navigable(n_down);
            map.tileAt(n_left).navigable = is_not_navigable(n_left);
            map.tileAt(n_right).navigable = is_not_navigable(n_right);
        }
    };
    std::for_each(begin(edge_tiles), end(edge_tiles), set_edge_tile_navigability);
    auto set_corner_tile_navigability = [&](TileCoord coord)
    {
        Tile &tile = map.tileAt(coord);
        if (tile.dir == TileDir::Center && tile.type == TileType::Rock)
        {
            map.tileAt(coord).navigable = (1u << TILE_IS_SOLID_BIT_OFFSET);
            return;
        }
        map.tileAt(coord).navigable = (1u << TILE_IS_SOLID_BIT_OFFSET);
    };
    std::for_each(begin(edge_tiles), end(edge_tiles), set_corner_tile_navigability);

    auto make_walls_solid = [&](Map &map, TileCoord coord)
    {
        Tile &tile = map.tileAt(coord);
        if (tile.dir == TileDir::Center && tile.type == TileType::Rock)
        {
            map.tileAt(coord).navigable = (1u << TILE_IS_SOLID_BIT_OFFSET) |
                                          (1u << TILE_BLOCKS_FLOWFIELD_BIT_OFFSET) |
                                          (1u << TILE_BLOCKS_UNITS_BIT_OFFSET);
            return;
        }
        else if (tile.dir != TileDir::Center && tile.type == TileType::Rock)
        {
            map.tileAt(coord).navigable = (1u << TILE_IS_SOLID_BIT_OFFSET);
        }
    };
    forEachTile(map, make_walls_solid);
}

void EditorScreen::createBorders()
{
    auto borders = extractBorders(data.map, TileType::Rock);
    std::vector<std::vector<Vertex>> m_border_verts;
    // m_borders = extractBorder2(tileCoordAt(mouse_pos));
    m_border_verts.clear();
    std::size_t vertex_count = 0;
    for (std::vector<Vec2> &border : borders)
    {
        border = connectStraightSegments(border);
        if (border.empty())
        {
            continue;
        }
        border.push_back(border.front());
        m_border_verts.push_back(
            getPathMeshCircular(border,
                                m_border_properties.width,
                                m_border_properties.corner_radius,
                                m_border_properties.color,
                                m_border_properties.color,
                                m_border_properties.color,
                                m_border_properties.color));
        vertex_count += m_border_verts.back().size();
    }
    m_border_vertices_vbo.initialize(GlBufferType::VBO, vertex_count * sizeof(Vertex));
    std::size_t offset = 0;
    for (std::vector<Vertex> &verts : m_border_verts)
    {
        std::for_each(begin(verts), end(verts), [](Vertex &vert)
                      { vert.pos.y += render::g_drop_shadow_offset; });
        std::size_t bytes_size = verts.size() * sizeof(Vertex);
        m_border_vertices_vbo.setData(bytes_size, verts.data(), offset);
        offset += bytes_size;
    }
    VAOId layout;
    layout.vertex_attirbutes = {
        makeAttribute<Vec2>(),
        makeAttribute<Color>(),
        makeAttribute<Vec2>(),
        makeAttribute<float>()};
    layout.vertex_size = sizeof(Vertex);
    m_border_vertices_vao.init(layout, 0, m_border_vertices_vbo.getHandle());
}