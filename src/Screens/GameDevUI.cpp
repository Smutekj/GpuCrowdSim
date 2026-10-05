#include "GameDevUI.h"

#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl2.h>
#include <imgui_stdlib.h>

#include "PostEffects.h"

#include "Bridge.h"
#include "Game.h"
#include "Window.h"
#include "FluidSystem.h"
#include "EnemySystemGPU.h"
#include "PathfindingGPU.h"

namespace devui
{

    static void drawLightsUI(Game &m_game)
    {
        static Color s_light_clear_color;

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
    static void drawWaterUI(Game &m_game)
    {
        ImGui::Checkbox(("Simulate water"), &m_game.m_simulate_water);
        ImGui::InputFloat("Water Update dt", &fluids::s_water_properties.m_water_dt);
        ImGui::InputFloat("Gravity", &fluids::s_water_properties.m_mass_gravity);
        ImGui::InputFloat("Attraction", &fluids::s_water_properties.m_water_attraction);
        ImGui::InputFloat("Repulsion", &fluids::s_water_properties.m_water_repulsion);
        ImGui::InputFloat("Viscosity", &fluids::s_water_properties.m_viscosity);
        ImGui::InputFloat("Reference Pressure", &fluids::s_water_properties.m_reference_pressure_weight);
        ImGui::InputFloat("Pressure Coeff", &fluids::s_water_properties.m_pressure_coeff);
        ImGui::InputFloat("Slow", &fluids::s_water_properties.m_water_slow);
        ImGui::InputFloat("Max Vel", &fluids::s_water_properties.m_max_particle_vel);
        ImGui::InputFloat("Max Acc", &fluids::s_water_properties.m_max_particle_acc);

        ImGui::Text("Input");
        ImGui::InputFloat("Particle Render Size", &fluids::s_water_properties.m_render_particle_size_factor);
        ImGui::InputFloat("Particle Size", &m_game.m_particles_size);
        ImGui::InputFloat("Insert Region Size", &m_game.m_particles_insert_size);
        ImGui::InputInt("Particles Count", &m_game.m_particles_insert_count);
        if (ImGui::Button("Clear Particles"))
        {
            fluids::clearWaterParticles();
        }
        // ImGui::InputFloat("m_radius_perturbation ", &fluids::s_water_properties.m_radius_perturbation);
        // ImGui::InputFloat("m_radius_size_factor ", &fluids::s_water_properties.m_radius_size_factor);
        // ImGui::InputFloat("m_radius_time_factor ", &fluids::s_water_properties.m_radius_time_factor);
        // ImGui::InputFloat("m_threshold_value ", &fluids::s_water_properties.m_threshold_value);
        // ImGui::InputFloat("Drinking Speed", &fluids::s_water_properties.m_drinking_speed);
        // ImGui::InputFloat("Drinking Attraction", &fluids::s_water_properties.m_drinking_player_attraction);
        // ImGui::InputFloat("m_threshold_perturbation ", &fluids::s_water_properties.m_threshold_perturbation);
        // ImGui::InputFloat("m_threshold_size_factor ", &fluids::s_water_properties.m_threshold_size_factor);
        // ImGui::InputFloat("m_threshold_time_factor ", &fluids::s_water_properties.m_threshold_time_factor);
        ImGui::InputFloat("Force Smooth Distance ", &fluids::s_water_properties.m_force_smooth_distance);
        ImGui::InputFloat("Repulsion Force", &fluids::s_water_properties.m_repulsion_force);
        ImGui::InputFloat("u_water_range ", &fluids::s_water_properties.m_water_range);
    }

    static void drawLayersUI(Game &m_game)
    {
        auto p_bloom = static_cast<BloomPhysical *>(m_game.m_layers.getLayer("Bloom")->getEffect(0));

        ImGui::InputFloat("Source Weight", &p_bloom->source_weight);
        ImGui::InputFloat("Modulation", &p_bloom->color_modulation);
    }

    static void drawGraphicsUI(Game &m_game)
    {
        ImGui::Text("Graphics");
        ImGui::Checkbox("Draw Background", &m_game.m_draw_background);
        ImGui::InputFloat("Background Size Factor", &m_game.m_background_size_factor);
    }
    static void drawPlayerUI(Game &m_game)
    {
        ImGui::Text("Player Motion");

        bool tentacles_changed = false;
        static float tentacles_freq = 2.5f;
        static float tentacles_damp = 1.3f;
        static float tentacles_r_factor = 0.8f;
        static float tentacles_wiggle_freq = 1.f;
        static float tentacles_wiggle_amp = TILE_DIM;
        tentacles_changed |= ImGui::InputFloat("Tentacle Freq", &tentacles_freq);
        tentacles_changed |= ImGui::InputFloat("Tentacle Damp", &tentacles_damp);
        tentacles_changed |= ImGui::InputFloat("Tentacle R factor", &tentacles_r_factor);
        tentacles_changed |= ImGui::InputFloat("Tentacle Wiggle Freq", &tentacles_wiggle_freq);
        tentacles_changed |= ImGui::InputFloat("Tentacle Wiggle Amp", &tentacles_wiggle_amp);
        if (tentacles_changed)
        {
            auto comps = m_game.m_world.getComponents<TentaclesComponent>().getSpan();
            for (auto &[comp, id] : comps)
            {
                comp.wiggle_amplitude = tentacles_wiggle_amp;
                comp.wiggle_freq = tentacles_wiggle_freq;
                comp.damp = tentacles_damp;
                comp.freq = tentacles_freq;
                comp.r_factor = tentacles_r_factor;
            }
        }

        ImGui::InputFloat("Turn Speed", (float *)&m_game.turn_speed_factor);
        ImGui::InputFloat("Turn Reactivity", (float *)&m_game.turn_responsivity_factor);
        ImGui::InputFloat("Mining Time", (float *)&m_game.m_mining_time);
        ImGui::InputFloat("Attack Speed", (float *)&m_game.m_player_attack_speed);
        ImGui::InputFloat("Attack Damage", (float *)&m_game.m_player_damage);
        ImGui::InputFloat("Projectile Speed", (float *)&m_game.m_player_projectile_speed);
        static float mining_anim_amplitude = 0.05;
        static float mining_anim_speed = 10.f;
        if (ImGui::InputFloat("Mining Anim Amplitude", &mining_anim_amplitude))
        {
            render::getShader(render::MapShaderId::Tiles).setUniform("u_mining_displacement_amplitude", mining_anim_amplitude);
        }
        if (ImGui::InputFloat("Mining Anim Speed", &mining_anim_speed))
        {
            render::getShader(render::MapShaderId::Tiles).setUniform("u_mining_displacement_speed", mining_anim_speed);
        }
    }
    static void drawMapGenerationUI(Game &m_game)
    {
        ImGui::Text("Map");
        bool value_changed = false;

        value_changed |= ImGui::InputFloat("Cave Size", &world_gen::g_world_gen_properties.cave_size);
        value_changed |= ImGui::InputFloat("Threshold", &world_gen::g_world_gen_properties.threshold);
    }

    static void drawCameraUI(Game &m_game)
    {
        ImGui::Text("Camera");
        bool value_changed = false;

        ImGui::InputFloat("Pitch", &m_game.m_camera3d.pitch);
        ImGui::InputFloat("fovY", &m_game.m_camera3d.fovY);
        ImGui::InputFloat("aspect", &m_game.m_camera3d.aspect);
        ImGui::InputFloat("zNear", &m_game.m_camera3d.zNear);
        ImGui::InputFloat("zFar", &m_game.m_camera3d.zFar);
        ImGui::InputFloat("minDistance", &m_game.m_camera3d.minDistance);
        ImGui::InputFloat("maxDistance", &m_game.m_camera3d.maxDistance);
        ImGui::InputFloat("minPitch", &m_game.m_camera3d.minPitch);
        ImGui::InputFloat("maxPitch", &m_game.m_camera3d.maxPitch);
    }

    static void drawCombatUI(Game &m_game)
    {
        ImGui::Text("Combat");
        bool value_changed = false;
        ImGui::Checkbox("Show Nav Points", &m_game.m_enemy_system.m_show_navpoints);
        ImGui::Checkbox("Show Health Bars", &m_game.m_enemy_system.m_show_health_bars);
        ImGui::Checkbox("Show Attack Targets", &m_game.m_enemy_system.m_show_attack_targets);
        ImGui::Checkbox("Show Flowfield", &m_game.m_show_flowfield);
        ImGui::Checkbox("Show Targets GPU", &agents::s_show_targets);
        ImGui::Checkbox("Show Collision Grid", &agents::g_draw_collision_grid);
        ImGui::Checkbox("Update Flowfield", &m_game.m_continous_flowfield_update);
        ImGui::Text("New Enemies");
        ImGui::InputInt("Insert Count", &m_game.m_new_enemies_count);
        ImGui::InputFloat("Insert Density", &m_game.m_new_enemies_insertion_density);
        ImGui::InputFloat("Enemy Speed", &m_game.m_new_enemy_speed);
        ImGui::InputFloat("Enemy Radius", &m_game.m_new_enemy_radius);

        if (ImGui::Button("Recompile Shaders"))
        {
            agents::recompileShaders();
            pathfinding::recompileShaders();
        }
        value_changed |= ImGui::InputFloat("Repulsion Strength", &agents::s_simulation_properties.m_repulsion_force);
        value_changed |= ImGui::InputFloat("Slow Factor", &agents::s_simulation_properties.m_slow);
        // value_changed |= ImGui::InputFloat("Repulsion Radius", &m_game.m_boid_repulsion_radius);
        // value_changed |= ImGui::InputFloat("Align Radius", &m_game.m_boid_align_radius);
        // value_changed |= ImGui::InputFloat("Align Strength", &m_game.m_boid_align_strength);
        // value_changed |= ImGui::InputFloat("Target Strength", &m_game.m_boid_target_strength);
        // value_changed |= ImGui::InputFloat("Avoid Obstacle Dist", &m_game.m_boid_avoid_obstacle_distance);
        // value_changed |= ImGui::InputFloat("Avoid Obstacle Strength", &m_game.m_boid_avoid_obstacle_strength);
        // value_changed |= ImGui::InputFloat("Avoid Stationary Strength", &m_game.m_enemy_system.m_avoid_stationary_strength);
        // value_changed |= ImGui::InputFloat("Overlap Strength", &m_game.m_enemy_system.m_boid_overlap_strength);
        // value_changed |= ImGui::InputFloat("Overlap Constraint Strength", &m_game.m_enemy_system.m_overlap_constraint_factor);
        // value_changed |= ImGui::InputFloat("Break Factor", &m_game.m_enemy_break_factor);

        if (value_changed)
        {
            auto &boids = m_game.m_world.getComponents<BoidComponent>();
            auto count = boids.size();
            for (std::size_t i = 0; i < count; ++i)
            {
                auto &[boid, entity_id] = boids.getAll()[i];
                boid.avoid_radius = m_game.m_boid_repulsion_radius;
                boid.avoid_strength = m_game.m_boid_repulsion_strength;
                boid.align_radius = m_game.m_boid_align_radius;
                boid.align_strength = m_game.m_boid_align_strength;
            }
            auto &navs = m_game.m_world.getComponents<NavigationComponent>();
            count = navs.size();
            for (std::size_t i = 0; i < count; ++i)
            {
                auto &[nav, entity_id] = navs.getAll()[i];
                nav.strength = m_game.m_boid_target_strength;
                nav.obstacle_avoidance_distance = m_game.m_boid_avoid_obstacle_distance;
                nav.obstacle_avoidance_strength = m_game.m_boid_avoid_obstacle_strength;
            }
            auto &mots = m_game.m_world.getComponents<MotionComponent>();
            count = mots.size();
            for (std::size_t i = 0; i < count; ++i)
            {
                auto &[mot, entity_id] = mots.getAll()[i];
                mot.break_factor = m_game.m_enemy_break_factor;
            }
        }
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
                .name = "Background",
                .draw = drawGraphicsUI,
            },
            UIWindowState{
                .name = "Player",
                .draw = drawPlayerUI,
            },
            UIWindowState{
                .name = "Water",
                .draw = drawWaterUI,
            },
            UIWindowState{
                .name = "Layers",
                .draw = drawLayersUI,
            },
        };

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
        if (ImGui::Button("Full Screen"))
        {
            static_cast<Window &>(m_game.m_window.getTarget()).setFullscreen();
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