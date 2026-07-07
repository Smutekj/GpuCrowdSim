#pragma once

#include "Screen.h"
#include "DrawLayer.h"
#include "Assets.h"
#include "Utils/Scheduler.h"
#include "PostOffice.h"
#include "Layout.h"
#include "UIElements.h"


class PauseScreen : public Screen
{
public:
    PauseScreen(Renderer &window,
                   Assets &assets,
                   PostOffice &messenger);

    void handleEvent(const SDL_Event &event) final;
    void update(float dt) final;
    void draw(Renderer &window) final;
    void activate() override;

private:
    void makeUI();

private:
    PostOffice &m_messenger;
    Assets &m_assets;
    Renderer &m_window;
    LayersHolder m_layers;

    Scheduler m_scheduler;

    ui::UI m_ui;

    std::array<TextContent, 1> m_texts;
    std::array<IconButton, 3> m_buttons;

    ui::UIElementId m_resume_button_id = ui::NULL_ELEMENT;

    
};
