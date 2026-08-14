
#include "ShadersScreen.h"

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
using namespace bones;

// BOOST_DESCRIBE_STRUCT(BlurredRect, (), (fill_color, outline_color, outline_width, blur, corner_radius));
// BOOST_DESCRIBE_STRUCT(SpriteDrawable, (), (color));
// BOOST_DESCRIBE_STRUCT(AniamtedSpritex, (), ());
//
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
static void drawShaderUniforms(ShaderProgram &shader)
{
    auto &uniforms = shader.getUniforms().uniforms;

    for (auto &[key, uniform] : uniforms)
    {
        auto draw_ui_element = [&key, &shader, &uniform](auto &&v)
        {
            using T = std::decay_t<decltype(v)>;
            if (drawSpecLine<T>(v, key))
            {
                shader.setUniform(key, v);
                uniform.needs_update = true;
            }
        };
        std::visit(draw_ui_element, uniform.value);
    }
}

ShadersScreen::ShadersScreen(Renderer &window,
                             Assets &assets,
                             PostOffice &messenger)
    : m_messenger(messenger),
      m_assets(assets),
      m_window(window)
{
    auto win_size = m_window.getTargetSize();
    std::filesystem::path shaders_directory = std::string{RESOURCES_DIR} + "Shaders/";
    m_layers.addLayer("Window", 2, {}, win_size.y, win_size.x);
    m_layers.getCanvas("Window").registerDrawable<BlurredRect>(m_assets.shaders.getShader(ShaderId::RoundedRect));
    m_layers.getCanvas("Window").registerDrawable<AnimatedSpritex>(m_assets.shaders.getShader(ShaderId::ElectroWall));
}

void ShadersScreen::handleEvent(const SDL_Event &event)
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
        resizeInstance(m_window.getTargetSize());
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
    case SDL_KEYUP:
    {
        handleKeyUpEvent(event.key);
        break;
    }
    }
}

void ShadersScreen::handleMouseMotion(const SDL_MouseMotionEvent &motion)
{
}

void ShadersScreen::handleMouseUpEvent(const SDL_MouseButtonEvent &mouse)
{
    if (mouse.button == SDL_BUTTON_LEFT)
    {
    }
}

void ShadersScreen::handleMouseDownEvent(const SDL_MouseButtonEvent &mouse)
{
    auto mouse_pos = m_window.getMouseInWorld();
    if (mouse.button == SDL_BUTTON_LEFT)
    {

        if (!m_left_button_held)
        {
            m_left_button_held = true;
        }
    }
}
void ShadersScreen::handleKeyDownEvent(const SDL_KeyboardEvent &key)
{
    s_button_pressed.at(key.keysym.scancode) = true;
    if (key.keysym.sym == SDLK_ESCAPE)
    {
    }
}
void ShadersScreen::handleKeyUpEvent(const SDL_KeyboardEvent &key)
{
    s_button_pressed.at(key.keysym.scancode) = false;
}

void ShadersScreen::update(float dt)
{
    m_scheduler.update(dt);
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
Variant variantFromIndex(std::size_t index)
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

void ShadersScreen::draw(Renderer &window)
{
    window.m_view = window.getDefaultView();
    auto win_size = window.getTargetSize();

    //! draw transparent background;
    RectangleSimple background(m_background_color);
    background.setPosition(win_size / 2.f);
    background.setScale(win_size);
    window.drawRectangle(background);
    window.drawAll();

    m_layers.clearAllLayers();
    m_layers.setView(window.m_view);
    if (m_selected_shader != ShaderId::Count)
    {
        auto instance_visitor = [&, this](auto &&instance)
        {
            m_layers.getCanvas("Window").drawBatched(instance, m_selected_textures, &m_assets.shaders.getShader(m_selected_shader));
        };
        std::visit(instance_visitor, m_selected_instance);
    }
    m_layers.drawInto(window);

    window.drawAll();

    s_ui_key_registry.clear();
    makeUI();
};

void ShadersScreen::makeUI()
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
        void (*on_click)(ShadersScreen &) = nullptr;
        void (*draw)(ShadersScreen &) = nullptr;
    };
    static std::array<UIWindowState, 1> s_windows = {
        UIWindowState{
            .name = "Back",
            .on_click = [](ShadersScreen &screen)
            {
                screen.m_messenger.send(StateChangeEvent{.type = StateChangeEventType::Resume});
            }}};

    if (ImGui::Begin("Menu"))
    {
        ImGui::Checkbox("Animation Running", &m_animation_running);
        ImGui::SameLine();
        if (ImGui::Button("Refresh shader"))
        {
            m_assets.shaders.refresh();
        }

        if (ImGui::BeginListBox("Shader Selection"))
        {
            for (int i = 0; i < (int)ShaderId::Count; ++i)
            {
                ShaderId shader_id = (ShaderId)i;
                std::string name = enumToString(shader_id);
                bool is_selected = shader_id == m_selected_shader;

                if (ImGui::Selectable(name.c_str(), is_selected))
                {
                    m_selected_shader = shader_id;
                }
                if (is_selected)
                {
                    ImGui::SetItemDefaultFocus();
                }
            }
            ImGui::EndListBox();
        }

        static int tex_slot = 0;
        if (ImGui::InputInt("Tex Slot", &tex_slot))
        {
            tex_slot = std::clamp(tex_slot, 0, 1);
        }
        if (ImGui::BeginListBox("Textures Selection"))
        {
            for (std::size_t i = 0; i < SPRITE_IDS_ARRAY.size(); ++i)
            {
                ShaderId shader_id = (ShaderId)i;
                bool is_selected = m_selected_sprite_id == i;

                if (ImGui::Selectable(SPRITE_IDS_ARRAY.at(i), is_selected))
                {
                    m_selected_textures.at(tex_slot) = m_assets.atlases.getTextures(i)[tex_slot];
                    m_selected_sprite_tex_rect = m_assets.atlases.getRect(i);
                    m_selected_sprite_id = i;
                }
                if (is_selected)
                {
                    ImGui::SetItemDefaultFocus();
                }
            }
            ImGui::EndListBox();
        }

        Vec2 win_size = m_window.getTargetSize();
        if (ImGui::BeginListBox("Instance Selection"))
        {
            for (std::size_t i = 0; i < std::variant_size_v<InstanceType>; ++i)
            {
                bool is_selected = m_selected_instance.index() == i;
                std::string name = m_instance_names.at(i);

                if (ImGui::Selectable(name.c_str(), is_selected))
                {
                    m_selected_instance = variantFromIndex<InstanceType>(i);
                    resizeInstance(win_size);
                }
            }
            ImGui::EndListBox();
        }

        //! specify instance attributes
        ImGui::Text("Instance Attributes");
        auto instance_visitor = [&, this](auto &&instance)
        {
            using T = std::decay_t<decltype(instance)>;

            if constexpr (std::is_same_v<T, BlurredRect>)
            {
                ImGui::InputFloat4("Fill Color", &instance.fill_color.r);
                ImGui::InputFloat4("Outline Color", &instance.outline_color.r);
                ImGui::InputFloat("Outline Width", &instance.outline_width);
                ImGui::InputFloat("Corner Radius", &instance.corner_radius);
                ImGui::InputFloat("Blur", &instance.blur);
            }
            else if constexpr (std::is_same_v<T, SpriteDrawable>)
            {
                ImGui::InputFloat4("Color", &instance.color.r);
                instance.tex_coords = {m_selected_sprite_tex_rect.pos_x, m_selected_sprite_tex_rect.pos_y};
                instance.tex_size = {m_selected_sprite_tex_rect.width, m_selected_sprite_tex_rect.height};
            }
            else if constexpr (std::is_same_v<T, AnimatedSpritex>)
            {
                // ImGui::InputFloat4("Color", &instance.color1.r);
                float color_f[4] = {instance.color.r / (255.f),
                                    instance.color.g / (255.f),
                                    instance.color.b / (255.f),
                                    instance.color.a / (255.f)};
                bool changed_value = ImGui::ColorPicker4("Color", color_f);
                instance.color = {(u_int8_t)(color_f[0] * 255),
                                  (u_int8_t)(color_f[1] * 255),
                                  (u_int8_t)(color_f[2] * 255),
                                  (u_int8_t)(color_f[3] * 255)};

                instance.tex_coord = {m_selected_sprite_tex_rect.pos_x, m_selected_sprite_tex_rect.pos_y};
                instance.tex_size = {m_selected_sprite_tex_rect.width, m_selected_sprite_tex_rect.height};
            }
        };
        std::visit(instance_visitor, m_selected_instance);

        if (m_selected_shader != ShaderId::Count)
        {
            drawShaderUniforms(m_assets.shaders.getShader(m_selected_shader));
        }
    }
    ImGui::End();

    if (ImGui::Begin("Textures"))
    {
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

void ShadersScreen::activate()
{
}

void ShadersScreen::resizeInstance(Vec2 win_size)
{
    if (m_selected_instance.valueless_by_exception())
    {
        return;
    }
    auto visitor = [&, this](auto &&instance)
    {
        using T = std::decay_t<decltype(instance)>;

        if constexpr (std::is_same_v<T, BlurredRect>)
        {
            instance.pos = win_size / 2.f;
            instance.scale = win_size / 2.f;
        }
        else if constexpr (std::is_same_v<T, SpriteDrawable>)
        {
            instance.trans = win_size / 2.f;
            instance.scale = win_size / 2.f;
        }
        else if constexpr (std::is_same_v<T, AnimatedSpritex>)
        {
            instance.pos = win_size / 2.f;
            instance.scale = win_size / 2.f;
        }
    };
    std::visit(visitor, m_selected_instance);
}
