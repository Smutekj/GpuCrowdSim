#pragma once

#include "Screen.h"
#include "DrawLayer.h"
#include "Assets.h"
#include "PostOffice.h"
#include "Layout.h"
#include "Game.h"
#include "UIElements.h"

class GameOverScreen : public Screen
{
public:
    GameOverScreen(Renderer &window,
                   Assets &asset,
                   PostOffice &messenger,
                   GameOverEvent game_result);

    void handleEvent(const SDL_Event &event) final;
    void update(float dt) final;
    void draw(Renderer &window) final;

private:
    void makeUI();

private:
    PostOffice &m_messenger;

    Assets &m_assets;
    Renderer &m_window;
    LayersHolder m_layers;

    Scheduler m_scheduler;
    GameOverEvent m_game_result;

    ui::UI m_ui;
    Stats m_stats;

    struct TextContent
    {
        int record = 0;
        float scale = 1.3;
        float x_offset = 0.;
        ColorByte outline_color = {0, 255, 0, 255};
        std::string top_text;
    } m_record_content;

    std::array<TextContent, 4> m_texts;

    ui::UIElement *m_stats_el = nullptr;
    ui::UIElement *m_record_el = nullptr;
    ui::UIElementId m_stats_button_id = ui::NULL_ELEMENT;

    struct ButtonContent
    {
        std::string text;
        std::function<void()> on_click;
    };
    std::array<ButtonContent, 3> s_buttons_content;

    ui::UIElementId m_ad_overlay_id;
    
    std::array<::Button, 3> m_ad_buttons;
    ::TextContent m_ad_text;
};
