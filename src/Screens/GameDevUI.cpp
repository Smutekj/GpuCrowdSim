#include "GameDevUI.h"

#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl2.h>
#include <imgui_stdlib.h>

#include "PostEffects.h"

#include "Bridge.h"
#include "Game.h"
#include "Window.h"
#include "EnemySystemGPU.h"
#include "PathfindingGPU.h"
#include "TimingsTree.h"
#include "Application.h"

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

namespace devui
{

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

    static void drawLightsUI(Game &m_game)
    {
        static Color s_light_clear_color;

        auto p_bloom_effect = static_cast<BloomPhysical *>(m_game.m_layers.getLayer("Bloom")->getEffect(0));
        ImGui::InputFloat("Bloom Threshold", &p_bloom_effect->brightness_threshold);
        ImGui::InputFloat("Bloom Radius", &p_bloom_effect->filter_radius);
        ImGui::Text("Light Properties");
        ImGui::Checkbox("Lights", &m_game.m_render_lights);
        ImGui::InputFloat4("Player Light Color", (float *)&m_game.m_world.get<LightSourceComponent>(0).color);
        ImGui::InputFloat("Player Light Radius", &m_game.m_world.get<LightSourceComponent>(0).radius);
        // ImGui::InputFloat4("Mouse Light Color", (float *)&m_game.m_lights.at(1).color);
        ImGui::InputFloat("Absorptivity", &render::s_light_properties.absorptivity);
        ImGui::InputFloat("Diffusivity", &render::s_light_properties.diffusivity);
        ImGui::InputInt("Iterations", &render::s_light_properties.simulation_iterations);
        ImGui::InputFloat("Light Hardness", &render::s_light_properties.hardness);
        ImGui::InputFloat("Cutoff", &render::s_light_properties.cutoff);
        ImGui::InputFloat("Shininess", &render::s_light_properties.shininess);
        ImGui::InputFloat4("Ambient Light", (float *)&m_game.m_light_mask_color);

        if (ImGui::Button("Clear Light"))
        {
            render::clearLight(s_light_clear_color);
        }
        ImGui::SameLine();
        ImGui::InputFloat4("Light Clear Color", (float *)&s_light_clear_color);
    }

    static void drawGraphicsUI(Game &m_game)
    {
        ImGui::Text("Graphics");
        ImGui::Checkbox("Draw Background", &m_game.m_draw_background);
        ImGui::InputFloat("Background Size Factor", &m_game.m_background_size_factor);
    }
    static void drawTimersUI(Game &m_game)
    {
        ImGui::Text("Timers");

        static std::unordered_map<std::string, bool> node_expanded;

        int depth = 0;
        std::vector<ImU32> group_colors; // color for the children of each currently open parent

        constexpr float INDENT = 16.f;

        auto draw_table_row = [&](const TimingsNode &node) -> bool
        {
            const bool is_leaf = node.children.empty();
            const bool expanded = node_expanded[node.name];

            ImGui::TableNextRow();

            // This row is a child of the innermost open parent -> use that parent's color
            if (!group_colors.empty())
            {
                ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, group_colors.back());
            }

            // Name column: indent + arrow (or spacer) + name
            ImGui::TableNextColumn();
            ImGui::Indent(depth * INDENT);
            if (!is_leaf)
            {
                const ImGuiDir dir = expanded ? ImGuiDir_Down : ImGuiDir_Right;
                if (ImGui::ArrowButton((node.name + "#001").c_str(), dir))
                {
                    node_expanded[node.name] = !expanded;
                }
            }
            else
            {
                // ImGui::Dummy(ImVec2(ImGui::GetFrameHeight(), ImGui::GetFrameHeight()));
            }
            ImGui::SameLine();
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(node.name.c_str());
            ImGui::Unindent(depth * INDENT);

            // Avg
            ImGui::TableNextColumn();
            char buf[32];
            snprintf(buf, sizeof(buf), "Avg: %.1f", node.stats.getAverage());
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetColumnWidth() - ImGui::CalcTextSize(buf).x - ImGui::GetStyle().CellPadding.x);
            ImGui::TextUnformatted(buf);

            // Max
            ImGui::TableNextColumn();
            snprintf(buf, sizeof(buf), "Max: %.1f", node.stats.getMax());
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetColumnWidth() - ImGui::CalcTextSize(buf).x - ImGui::GetStyle().CellPadding.x);
            ImGui::TextUnformatted(buf);

            if (expanded && !is_leaf)
            {
                // Children of this node share one color, derived from the parent's name
                const float hue = (std::hash<std::string>{}(node.name) % 360) / 360.f;
                ImColor color = ImColor::HSV(hue, 0.45f, 0.6f, 0.35f);
                group_colors.push_back(ImGui::GetColorU32(color, 1.f));
                return true;
            }
            return false;
        };

        auto after_row = [&](const TimingsNode &)
        {
            group_colors.pop_back();
        };

        ImGui::Text("Enemy count: %lu", agents::g_entity_count);
        ImGui::Text("Frame Avg: %.2f \t Max: %.2f", (float)g_frametime_stats.getAverage(), (float)g_frametime_stats.getMax());
        ImGui::NewLine();
        if (ImGui::BeginTable("timers", 3, ImGuiTableFlags_SizingStretchProp))
        {
            ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn("Avg", ImGuiTableColumnFlags_WidthFixed, 80.0f);
            ImGui::TableSetupColumn("Max", ImGuiTableColumnFlags_WidthFixed, 80.0f);

            g_timings.walkTree(draw_table_row, after_row);

            ImGui::EndTable();
        }
    }
    static void drawMapGenerationUI(Game &m_game)
    {
        ImGui::Text("Map");
        bool value_changed = false;

        value_changed |= ImGui::InputFloat("Border Width", &m_game.m_border_half_width);
        value_changed |= ImGui::InputFloat("Border Width Shader", &m_game.m_border_width_shader);
        value_changed |= ImGui::InputFloat("Border Smooth Width", &m_game.m_border_smooth_width);
        value_changed |= ImGui::InputFloat("Border Corner Radius", &m_game.m_border_radius);
        value_changed |= ImGui::InputFloat4("Border Color 1", &m_game.m_border_color1.r);
        value_changed |= ImGui::InputFloat4("Border Color 2", &m_game.m_border_color2.r);
        value_changed |= ImGui::InputFloat("Shadow Offset", &render::g_drop_shadow_offset);
        value_changed |= ImGui::InputFloat("Shadow Color Factor", &render::g_shadow_color_factor);

        if (ImGui::ColorPicker3("Ground Color", &render::g_ground_color.r))
        {
        }
        ImGui::ColorPicker3("Wall Color", &render::g_wall_color.r);
    }

    static bool drawParticleOwner(GPUParticleUpdateData &data)
    {
        ImGui::Text("Particles");
        bool changed = false;
        changed |= ImGui::InputFloat4("target_color1", &data.target_color1.r);
        changed |= ImGui::InputFloat4("target_color2", &data.target_color2.r);
        changed |= ImGui::InputFloat2("force ", &data.force.x);
        changed |= ImGui::InputFloat2("final_size_factor ", &data.final_size_factor.x);
        changed |= ImGui::InputFloat("slow_factor ", &data.slow_factor);
        changed |= ImGui::InputFloat("alpha_change_speed1 ", &data.alpha_change_speed1);
        changed |= ImGui::InputFloat("alpha_change_speed2 ", &data.alpha_change_speed2);
        changed |= ImGui::InputFloat("angle_vel ", &data.angle_vel);
        static constexpr const char *particle_types[] = {"Sprite", "RoundedRect", "Triangle"};
        int selected_type = static_cast<int>(data.type);
        if (ImGui::Combo("Particle Type", &selected_type, particle_types, 3))
        {
            data.type = static_cast<ParticleType>(selected_type);
            changed = true;
        }
        return changed;
    }
    static void drawParticlesUI(Game &m_game)
    {
        ParticleOwnersStorage &owner_storage = m_game.m_assets.particles;

        static uint32_t selected_storage_id = owner_storage.owners.size();

        if (ImGui::BeginListBox("Entity Selection"))
        {
            for (uint32_t id = 0; id < owner_storage.alive_count; ++id)
            {
                bool is_selected = (id == selected_storage_id);
                if (ImGui::Selectable(owner_storage.owners.at(id).name.c_str(), is_selected))
                {
                    selected_storage_id = id;
                }
                if (is_selected)
                {
                    ImGui::SetItemDefaultFocus();
                }
            }
            ImGui::EndListBox();
        }

        bool changed = false;
        if (selected_storage_id != owner_storage.owners.size())
        {
            GPUParticleUpdateData *data = owner_storage.getOwner(selected_storage_id);
            changed |= drawParticleOwner(*data);

            //! selecte sprite
            if (ImGui::BeginListBox("Sprite Selection"))
            {
                uint32_t selected_sprite_id = data->sprite_id;
                auto &sprite_atlas = m_game.m_assets.atlases.getAtlas(TextureId::ParticlesAtlas);
                for (uint32_t sprite_atlas_id = 0; sprite_atlas_id < sprite_atlas.size(); ++sprite_atlas_id)
                {
                    std::string name = sprite_atlas.at(sprite_atlas_id).sprite_name;
                    bool is_selected = sprite_atlas_id == selected_sprite_id;
                    if (ImGui::Selectable(name.c_str(), is_selected))
                    {
                        data->sprite_id = sprite_atlas_id;
                        changed = true;
                    }
                    if (is_selected)
                    {
                        ImGui::SetItemDefaultFocus();
                    }
                }
                ImGui::EndListBox();
            }
        }
        if (changed)
        {
            particles::setOwners(owner_storage);
        }

        static std::string s_new_owner_name = "New Owner";
        ImGui::InputText("New Name", &s_new_owner_name);
        if (ImGui::Button("Insert Owner"))
        {
            //! add only when name is unique
            if (!owner_storage.getOwner(s_new_owner_name))
            {
                uint32_t new_owner_id = owner_storage.addOwner({}, s_new_owner_name);
                selected_storage_id = new_owner_id;
            }
        }
    }
    static void drawCameraUI(Game &m_game)
    {
        ImGui::Text("Camera");
        bool value_changed = false;

        // ImGui::SliderFloat("Pitch", &m_game.m_camera3d.pitch, 0.f, std::numbers::pi_v<float>);
        // ImGui::SliderFloat("fovY", &m_game.m_camera3d.fovY, 0.f, 10.f);
        // ImGui::SliderFloat("zNear", &m_game.m_camera3d.zNear, 0.f, 50.f);
        // ImGui::SliderFloat("zFar", &m_game.m_camera3d.zFar, 0.f, 50.f);
        ImGui::InputFloat3("Sun Pos", &agents::g_sun_pos.x);
        ImGui::InputFloat3("Sun Color", &agents::g_sun_color.x);
        ImGui::InputFloat3("Sun Dir", &m_game.m_light_dir.x);
        ImGui::SliderFloat("Sun Dist", &m_game.m_light_dist_factor, 0.5f, 4.f);
        ImGui::InputFloat3("Ambient Color", &agents::g_ambient_color.x);
        ImGui::InputFloat("Sun Intensity", &agents::g_sun_intensity);
        ImGui::InputFloat("Sun Emissivity", &agents::g_emissive);
        ImGui::NewLine();
        // ImGui::SliderFloat("minDistance", &m_game.m_camera3d.minDistance, 0., 50.f);
        // ImGui::SliderFloat("maxDistance", &m_game.m_camera3d.maxDistance, 0., 50.f);
        // ImGui::SliderFloat("minPitch", &m_game.m_camera3d.minPitch, 0.f, std::numbers::pi_v<float>);
        // ImGui::SliderFloat("maxPitch", &m_game.m_camera3d.maxPitch, 0.f, std::numbers::pi_v<float>);
    }

    static void drawCombatUI(Game &m_game)
    {
        ImGui::Text("Combat");
        bool value_changed = false;
        ImGui::Checkbox("Show Flowfield", &m_game.m_show_flowfield);
        ImGui::SameLine();
        ImGui::InputInt("Flowfield Id", (int *)&m_game.m_drawn_flowfield_id);

        ImGui::SliderInt("Game Speed", (int *)&m_game.m_game_speed, 0, 3);
        ImGui::Text("New Enemies");
        ImGui::SliderInt("Enemy Goal", (int *)&m_game.m_new_enemy_goal_id, 0, MAX_FLOWFIELDS_COUNT);
        ImGui::SliderInt("Enemy Team", (int *)&m_game.m_new_enemy_team_id, 0, MAX_TEAMS_COUNT);
        
        drawEnumSelection(m_game.m_new_enemy_type, "Enemy Type");
        ImGui::InputInt("Insert Count", &m_game.m_new_enemies_count);
        ImGui::InputFloat("Enemy Radius", &m_game.m_new_enemy_radius);
        ImGui::InputFloat("Insert Density", &m_game.m_new_enemies_insertion_density);

        ImGui::Text("Units");
        ImGui::InputFloat("Agent Repulsion Strength", &agents::s_simulation_properties.m_agent_repulsion_factor);
        // ImGui::InputFloat("Repulsion Strength", &agents::s_simulation_properties.m_repulsion_force);
        ImGui::InputFloat("Slow Factor", &agents::s_simulation_properties.m_slow);
        // ImGui::InputFloat("Cpu Unit Slow", &agents::s_simulation_properties.m_cpu_unit_slow);
        // ImGui::InputFloat("Push Strength", &agents::s_simulation_properties.boid_push_strength);
        // ImGui::InputFloat("Boid Align", &agents::s_simulation_properties.boid_align_strength);
        ImGui::InputInt("Solver Iterations", (int*)&agents::s_simulation_properties.gpu_solver_iterations);
        // ImGui::InputInt("Push Iterations", &agents::s_simulation_properties.push_iterations);
    }

    void draw(utils::Vector2i window_size, Game &m_game)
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
            void (*on_click)(Game &) = nullptr;
            void (*draw)(Game &) = nullptr;
        };
        static std::array s_windows = {
            UIWindowState{
                .name = "Lights",
                .draw = drawLightsUI,
            },
            UIWindowState{
                .name = "Restart",
                .on_click= [](Game& game){
                    game.restartGame();
                },
            },
            UIWindowState{
                .name = "Camera",
                .draw = drawCameraUI,
            },
            UIWindowState{
                .name = "Combat",
                .draw = drawCombatUI,
            },
            UIWindowState{
                .name = "Map",
                .draw = drawMapGenerationUI,
            },
            UIWindowState{
                .name = "FullScreen",
                .on_click = [](Game &m_game)
                {
                    static_cast<Window &>(m_game.m_window.getTarget()).setFullscreen();
                }}};

        constexpr int NAV_BAR_HEIGHT = 20;
        ImVec2 window_pos = {0, 0};
        ImGui::SetNextWindowPos(window_pos);
        // ImGui::SetNextWindowSize({window_size.x, NAV_BAR_HEIGHT});
        if (ImGui::Begin("TopNavBar", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoTitleBar))
        {
            for (UIWindowState &window_state : s_windows)
            {

                if (ImGui::Button(window_state.name, ImVec2{window_size.x / (float)(s_windows.size() + 1), (float)NAV_BAR_HEIGHT}))
                {
                    if (!window_state.on_click)
                    {
                        window_state.is_open = !window_state.is_open;
                    }
                    else
                    {
                        window_state.on_click(m_game);
                    }
                }
                ImGui::SameLine();
            }
        }
        int height = ImGui::GetWindowHeight();
        int width = ImGui::GetWindowWidth();
        ImGui::End();

        //! timers window
        ImGuiIO &io = ImGui::GetIO();
        // Anchor the window's top-right corner to the top-right corner of the screen
        ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x, height), ImGuiCond_Always, ImVec2(1.0f, 0.0f));
        ImGui::SetNextWindowSize(ImVec2(300.0f, 0.0f)); // width 200, height auto
        if (ImGui::Begin("Timers", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            drawTimersUI(m_game);
        }
        ImGui::End();

        window_pos.y = height;

        for (UIWindowState &window_state : s_windows)
        {

            if (window_state.is_open && window_state.draw)
            {
                ImGui::SetNextWindowPos(window_pos);
                if (ImGui::Begin((std::string{window_state.name} + "##0").c_str(), &window_state.is_open))
                {
                    window_state.draw(m_game);
                }
                int height = ImGui::GetWindowSize().y;
                ImGui::End();

                window_pos.y += height;
            }
        }

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    }

    bool handleEvent(const SDL_Event &event)
    {
        ImGui_ImplSDL2_ProcessEvent(&event);

        ImGuiIO &io = ImGui::GetIO();
        if (io.WantCaptureKeyboard && (event.type == SDL_KEYDOWN || event.type == SDL_KEYUP))
        {
            return true;
        }

        if (io.WantCaptureMouse &&
            (event.type == SDL_MOUSEBUTTONDOWN || event.type == SDL_MOUSEBUTTONUP ||
             event.type == SDL_MOUSEMOTION || event.type == SDL_MOUSEWHEEL))
        {
            return true;
        }

        return false;
    }

    void init(Window &window)
    {
        // Decide GL+GLSL versions
#if defined(IMGUI_IMPL_OPENGL_ES2)
        // GL ES 2.0 + GLSL 100 (WebGL 1.0)
        const char *glsl_version = "#version 100";
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#elif defined(IMGUI_IMPL_OPENGL_ES3)
        // GL ES 3.0 + GLSL 300 es (WebGL 2.0)
        const char *glsl_version = "#version 300 es";
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#elif defined(__APPLE__)
        // GL 3.2 Core + GLSL 150
        const char *glsl_version = "#version 150";
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG); // Always required on Mac
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
#else
        // GL 3.0 + GLSL 130
        const char *glsl_version = "#version 130";
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#endif

        // Setup Dear ImGui context
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO &io = ImGui::GetIO();
        (void)io;
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard; // Enable Keyboard Controls
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;  // Enable Gamepad Controls

        // Setup Dear ImGui style
        ImGui::StyleColorsDark();
        // ImGui::StyleColorsLight();
        ImGuiStyle &style = ImGui::GetStyle();
        // style.ScaleAllSizes(10.f); // Bake a fixed style scale. (until we have a solution for dynamic style scaling, changing this requires resetting Style + calling this again)
        // Setup Platform/Renderer backends
        ImGui_ImplSDL2_InitForOpenGL(window.getHandle(), window.getContext());
        ImGui_ImplOpenGL3_Init(glsl_version);
        /*---------------------------------------*/
    }

    void deinit()
    {
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplSDL2_Shutdown();
        ImGui::DestroyContext();
    }

} //! namespace devui