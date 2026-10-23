#pragma once

#include "Screen.h"
#include "DrawLayer.h"
#include "Assets.h"
#include "Utils/Scheduler.h"
#include "PostOffice.h"
#include "Layout.h"
#include "UIElements.h"
#include "Bones.h"
#include "Collisions/Shape.h"
#include "Assets.h"
#include "Sprites.h"
#include "BlurredRect.h"
#include "SpriteSystem.h"
#include "ParticleSystemGPU.h"
#include "GameWorld.h"

struct EmitterParameters
{
    float offset_min = 0.f;
    float offset_max = 1.f;

    float offset_angle = 0;
    float offset_angle_spread = 2.f * std::numbers::pi_v<float>;

    float angle = 0;
    float angle_spread = 2.f * std::numbers::pi_v<float>;
    ColorByte start_color1 = {255, 255, 255, 255};
    ColorByte start_color2 = {0, 0, 0, 0};

    float v1;
    float v2;

    Vec2 start_vel = {0, 0};
    float start_vel_min = 0.f;
    float start_vel_max = 1.f;
    float start_vel_angle_min = 0.f;
    float start_vel_angle_max = 2.f * std::numbers::pi_v<float>;

    Vec2 particle_scale_min = {0.f, 0.f};
    Vec2 particle_scale_max = {10.f, 10.f};

    float life_time = 1.f;
    float life_time_spread = 0.f;
};

class ShadersScreen : public Screen
{

public:
    ShadersScreen(Renderer &window,
                  Assets &assets,
                  PostOffice &messenger);

    void handleEvent(const SDL_Event &event) final;
    void update(float dt) final;
    void draw(Renderer &window) final;
    void activate() override;

private:
    void makeUI();

    void handleMouseUpEvent(const SDL_MouseButtonEvent &mouse);
    void handleMouseDownEvent(const SDL_MouseButtonEvent &mouse);
    void handleMouseMotion(const SDL_MouseMotionEvent &motion);
    void handleKeyDownEvent(const SDL_KeyboardEvent &key);
    void handleKeyUpEvent(const SDL_KeyboardEvent &key);
    
    void resizeInstance(Vec2 win_size);
    
    std::function<GPUParticle(Vec2 pos, EntityId owner_id, float time)> createEmitter();

private:
    PostOffice &m_messenger;
    ParticleOwnersStorage& m_particles;
    Assets &m_assets;
    Renderer &m_window;
    LayersHolder m_layers;

    Scheduler m_scheduler;

    using InstanceType = std::variant<BlurredRect, SpriteDrawable, AnimatedSpritex>;
    InstanceType m_selected_instance;
    std::array<std::string, 3> m_instance_names = {"Rect", "Sprite", "AnimatedSprite"};
    Color m_background_color = {0,0,0,1};
    TextureArray m_selected_textures = {};
    std::size_t m_selected_sprite_id = SPRITE_IDS_ARRAY.size();
    Rectf m_selected_sprite_tex_rect = {0,0,1,1};

    bool m_animation_running = true;
    bool m_left_button_held = false;
    ShaderId m_selected_shader = ShaderId::Count;
    
    EntityId m_max_entity_count = 0;
    std::vector<EntityId> m_entity_freelist;
    std::unordered_map<EntityId, std::string>  m_entities;
    
    GameWorld m_world;
    
    EmitterParameters m_emitter_params;
    
    
    std::string m_new_entity_name;
    EntityId m_selected_entity_id = NULL_ENTITY;
    uint32_t m_selected_particle_def_id = 0;
    GPUParticlesManager m_gpu_particles;
};

