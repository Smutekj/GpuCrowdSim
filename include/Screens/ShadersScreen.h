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

private:
    PostOffice &m_messenger;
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
};
