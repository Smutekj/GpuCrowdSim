
#include "EditorScreen.h"

#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl2.h>
#include <imgui_stdlib.h>

#include "boost/describe.hpp"

#include "nlohmann/json.hpp"

#include "ViewMatrix.h"

#include "BlurredRect.h"
#include "serializers.h"
#include "Utils/RandomTools.h"
#include "MapGenerator.h"

#include "Agent.h"
#include "EnemySystemGPU.h"
#include "PathfindingGPU.h"
#include "MapRenderer.h"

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
        if (key_name != "obj_type")
        {
            return drawEnumSelection(value, key_name);
        }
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
                           PostOffice &messenger)
    : m_messenger(messenger),
      m_assets(assets),
      m_window(window),
      m_camera(Vec2{0.f}, Vec2{0.f}, messenger)
{
    auto win_size = m_window.getTargetSize();
    std::filesystem::path shaders_directory = std::string{RESOURCES_DIR} + "Shaders/";
    m_layers.addLayer("Window", 2, {}, win_size.y, win_size.x);
    m_layers.getCanvas("Window").registerDrawable<BlurredRect>(m_assets.shaders.getShader(ShaderId::RoundedRect));
    m_layers.getCanvas("Window").registerDrawable<AnimatedSpritex>(m_assets.shaders.getShader(ShaderId::ElectroWall));

    loadMap(data.map, "map0.dat");
    data.map = smoothWorld(data.map);

    m_camera.setSize(Vec2{WORLD_SIZE * TILE_DIM / 2.f, WORLD_SIZE * TILE_DIM / 2.f * window.getTarget().getAspect()});
    m_camera.setPostition(WORLD_CENTER);
}

void EditorScreen::handleWheelEvent(const SDL_MouseWheelEvent &wheel)
{
    Map &map = data.map;
    float aspect = m_window.getTarget().getAspect();
    Vec2 max_camera_size = {map.map_size.x * TILE_DIM, aspect * map.map_size.x * TILE_DIM};
    Vec2 min_camera_size = {32 * TILE_DIM, aspect * 32 * TILE_DIM};
    if (wheel.y > 0)
    {
        m_camera.zoom(0.9f);
        Vec2 size = m_camera.getView().getSize();
        m_camera.setSize({std::max(min_camera_size.x, size.x), std::max(min_camera_size.y, size.y)});
    }
    else if (wheel.y < 0)
    {
        m_camera.zoom(1. / 0.9f);
        Vec2 size = m_camera.getView().getSize();
        m_camera.setSize({std::min(max_camera_size.x, size.x), std::min(max_camera_size.y, size.y)});
    }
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
    Vec2 mouse_pos = m_window.getMouseInWorld();
    if (mouse.button == SDL_BUTTON_LEFT)
    {
        s_left_button_held = false;
    }
    if (mouse.button == SDL_BUTTON_RIGHT)
    {
        s_right_button_held = false;
    }
}

void EditorScreen::handleMouseDownEvent(const SDL_MouseButtonEvent &mouse)
{
    Vec2 mouse_pos = m_window.getMouseInWorld();
    if (mouse.button == SDL_BUTTON_LEFT)
    {
        s_left_button_held = true;

        if (s_key_pushed[SDL_Scancode::SDL_SCANCODE_F])
        {
            world_gen::removeInside(tileCoordAt(mouse_pos), 3);
            data.map = smoothWorld(data.map);
        }
    }

    //! select with right click
    if (mouse.button == SDL_BUTTON_RIGHT)
    {
        s_left_button_held = true;
    }
}
void EditorScreen::handleKeyDownEvent(const SDL_KeyboardEvent &key)
{
    s_key_pushed.at(key.keysym.scancode) = true;
    if (key.keysym.sym == SDLK_ESCAPE)
    {
    }
}
void EditorScreen::handleKeyUpEvent(const SDL_KeyboardEvent &key)
{
    s_key_pushed.at(key.keysym.scancode) = false;

    Map &map = data.map;

    auto key_sym = key.keysym.sym;
    if (key_sym == SDLK_g)
    {
        generateNewMap({WORLD_SIZE, WORLD_SIZE});
        smoothWorld();
        saveMap(map, "map0.dat");
        map.changed_chunk_ids.clear();
        for (ChunkId chunk_id = 0; chunk_id < CHUNKS_IN_MAP_COUNT * CHUNKS_IN_MAP_COUNT; ++chunk_id)
        {
            map.changed_chunk_ids.push_back(chunk_id);
        }
    }
    if(key_sym == SDLK_s)
    {
        data.map = smoothWorld(data.map);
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
        if (mouse_screen_pos.x <= 5 || m_left_move)
        {
            new_pos = old_cam_pos + Vec2{-camera_displacement.x, 0.f};
        }
        if (mouse_screen_pos.x >= m_window.getTargetSize().x - 5 || m_right_move)
        {
            new_pos = old_cam_pos + Vec2{+camera_displacement.x, 0.f};
        }
        if (mouse_screen_pos.y <= 5 || m_up_move)
        {
            new_pos = old_cam_pos + Vec2{0.f, +camera_displacement.y};
        }
        if (mouse_screen_pos.y >= m_window.getTargetSize().y - 5 || m_down_move)
        {
            new_pos = old_cam_pos + Vec2{0.f, -camera_displacement.y};
        }
        new_pos = {std::clamp(new_pos.x, cam_scale.x, WORLD_DIM - cam_scale.x), std::clamp(new_pos.y, cam_scale.y, WORLD_DIM - cam_scale.y)};
        m_camera.setPostition(new_pos);
    }
    
}

void EditorScreen::update(float dt)
{
    m_scheduler.update(dt);
    moveCamera(dt);

    Vec2 mouse_pos = m_window.getMouseInWorld();
    TileCoord mouse_coord = tileCoordAt(mouse_pos);

    Map &map = data.map;

    if ((m_add_flowfield_target || s_key_pushed[SDL_SCANCODE_T]) && s_right_button_held)
    {
        pathfinding::insertFlowfieldTarget(mouse_coord, m_selected_flowfield_id);
    }

    m_map_edit.brush_on = s_key_pushed[SDL_Scancode::SDL_SCANCODE_W];
    //! erase
    if (s_key_pushed[SDL_Scancode::SDL_SCANCODE_D])
    {
        //! building
        std::vector<AgentId> to_erase;
        for (int iy = 0; iy < m_map_edit.rect_size.y; ++iy)
        {
            for (int ix = 0; ix < m_map_edit.rect_size.x; ++ix)
            {
                TileCoord rect_tile_pos = {mouse_coord.x + ix - m_map_edit.rect_size.x / 2,
                                           mouse_coord.y + iy - m_map_edit.rect_size.y / 2};
                uint32_t building_id = agents::g_units.findBuildingAt(rect_tile_pos);
                if (building_id != NULL_AGENT_ID)
                {
                    to_erase.push_back(building_id);
                }
            }
        }

        //! map
        for (int iy = 0; iy < m_map_edit.rect_size.y; ++iy)
        {
            for (int ix = 0; ix < m_map_edit.rect_size.x; ++ix)
            {
                TileCoord rect_tile_pos = {mouse_coord.x + ix - m_map_edit.rect_size.x / 2,
                                           mouse_coord.y + iy - m_map_edit.rect_size.y / 2};
                map.setTileAt(rect_tile_pos, TileType::None);
            }
        }
    }
    if (m_map_edit.brush_on)
    {
        for (int iy = 0; iy < m_map_edit.rect_size.y; ++iy)
        {
            for (int ix = 0; ix < m_map_edit.rect_size.x; ++ix)
            {
                TileCoord rect_tile_pos = {mouse_coord.x + ix - m_map_edit.rect_size.x / 2,
                                           mouse_coord.y + iy - m_map_edit.rect_size.y / 2};
                map.setTileAt(rect_tile_pos, m_map_edit.tile_type, TileDir::Center);
            }
        }
    }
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

template <class Variant, std::size_t I = 0>
static Variant variantFromIndex(std::size_t index)
{
    if constexpr (I >= std::variant_size_v<Variant>)
    {
        throw std::runtime_error{"Variant index " + std::to_string(I + index) + " out of bounds"};
    }
    else
    {
        return index == 0
                   ? Variant{std::in_place_index<I>}
                   : variantFromIndex<Variant, I + 1>(index - 1);
    }
}

void EditorScreen::drawWorld(Renderer &window)
{
    Vec2 mouse_pos = window.getMouseInWorld();
    TileCoord mouse_coord = tileCoordAt(mouse_pos);

    const Map &map = data.map;
    //! draw grid
    if (m_map_edit.draw_grid)
    {
        RectangleSimple line;
        line.m_color = Color{0.7, 0.7, 0.7, 0.5};
        //! horizontal lines
        for (int ix = 0; ix <= map.map_size.x; ++ix)
        {
            line.setPosition(ix * TILE_DIM, map.map_size.y * TILE_DIM / 2.f);
            line.setScale(TILE_DIM / 40.f, map.map_size.y * TILE_DIM / 2.f);
            window.drawBatched(line, TextureArray{}, &m_assets.shaders.getShader(ShaderId::SmoothLine));
        }
        //! vertical lines
        line.setRotation(std::numbers::pi_v<float> / 2.f);
        for (int iy = 0; iy <= map.map_size.y; ++iy)
        {
            line.setPosition(map.map_size.x * TILE_DIM / 2.f, iy * TILE_DIM);
            line.setScale(TILE_DIM / 40.f, map.map_size.x * TILE_DIM / 2.f);
            window.drawBatched(line, TextureArray{}, &m_assets.shaders.getShader(ShaderId::SmoothLine));
        }
    }

    //! draw brush
    if (m_map_edit.draw_brush)
    {
        for (int iy = 0; iy < m_map_edit.rect_size.y; ++iy)
        {
            for (int ix = 0; ix < m_map_edit.rect_size.x; ++ix)
            {
                Vec2 rect_tile_pos = Vec2{mouse_coord.x + ix - m_map_edit.rect_size.x / 2,
                                          mouse_coord.y + iy - m_map_edit.rect_size.y / 2};
                BlurredRect rect;
                rect.pos = TILE_DIM * rect_tile_pos + Vec2{TILE_DIM / 2.f};
                rect.scale = TILE_DIM / 2.f;
                rect.corner_radius = 0.f;
                rect.fill_color = {0, 0.5, 0., 0.3};
                window.drawBatched(rect);
            }
        }
    }
    window.drawAll();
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
    window.drawAll();

    //! draw Map
    float max_caster_height = 10.f * TILE_DIM;
    float map_size_x = WORLD_DIM;
    Vec2 camera_size = m_camera.getView().getSize();
    float r = glm::length(glm::vec2(camera_size.x, camera_size.y)) + max_caster_height;
    float dist = m_light_dist_factor * r;
    glm::vec3 light_target = glm::vec3(WORLD_CENTER.x, WORLD_CENTER.y, 0.f);
    glm::vec3 light_pos = light_target - glm::normalize(m_light_dir) * dist;
    glm::mat4 light_proj = glm::ortho(-r, r, -r, r, 0.f, 2.1f * dist);
    glm::mat4 light_view = glm::lookAt(light_pos, light_target, glm::vec3(0.f, 0.f, 1.f));
    glm::mat4 light_vp = light_proj * light_view;
    // render::renderMapShadow(m_window, m_assets, light_vp);

    render::renderMap(data.map,
                      Rectf{m_camera.getPostition().x - m_camera.getView().getScale().x,
                            m_camera.getPostition().y - m_camera.getView().getScale().y,
                            m_camera.getView().getSize().x,
                            m_camera.getView().getSize().y},
                      m_window,
                      m_assets,
                      getMatrix(m_camera.getView()),
                      light_vp);

    if (m_draw_flowfield)
    {
        pathfinding::draw(m_window, getMatrix(m_camera.getView()), m_selected_flowfield_id);
    }

    window.m_view = m_camera.getView();
    m_layers.clearAllLayers();
    m_layers.setView(window.m_view);
    // m_layers.drawInto(window)

    drawWorld(window);
    window.drawAll();

    //! imgui
    s_ui_key_registry.clear();
    makeUI();
};

void EditorScreen::makeUI()
{
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL2_NewFrame();
    ImGui::NewFrame();

    auto drawMapUI = [this]()
    {
        ImGui::Text("Map");
        bool value_changed = false;

        value_changed |= ImGui::InputFloat("Cave Size", &world_gen::g_world_gen_properties.cave_size);
        value_changed |= ImGui::InputFloat("Threshold", &world_gen::g_world_gen_properties.threshold);
        value_changed |= ImGui::InputFloat("Shadow Offset", &render::g_drop_shadow_offset);
        value_changed |= ImGui::InputFloat("Shadow Color Factor", &render::g_shadow_color_factor);
    };

    auto drawSpawnerUI = [this]()
    {
        ImGui::Text("Spawner");
        bool value_changed = false;
        // drawUI();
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
            .name = "Play",
            .on_click = [](EditorScreen &screen)
            {
                screen.m_messenger.send(StateChangeEvent{.type = StateChangeEventType::Resume});
            }},
        UIWindowState{
            .name = "Map",
            .draw = drawMapUI,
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
