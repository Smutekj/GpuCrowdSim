#pragma once

#include "Screen.h"
#include "DrawLayer.h"
#include "Assets.h"
#include "Utils/Scheduler.h"
#include "PostOffice.h"
#include "Layout.h"
#include "UIElements.h"

class SettingsScreen : public Screen
{
public:
    SettingsScreen(Renderer &window,
                   Assets &assets,
                   PostOffice &messenger);

    void handleEvent(const SDL_Event &event) final;
    void update(float dt) final;
    void draw(Renderer &window) final;

private:
    ui::UIElementId makeSlider(ui::UIElementId parent,
                               const std::string &name,
                               float value,
                               float min,
                               float max,
                               std::function<void(float)> on_change = nullptr,
                               int fixed_ticks_count = -1);
    ui::UIElementId makeSlider(ui::UIElementId parent,
                               const std::string &name,
                               float *value,
                               float min,
                               float max,
                               std::function<void(float)> on_change = nullptr,
                               int fixed_ticks_count = -1);
    ui::UIElementId makeCheckBox(ui::UIElementId parent,
                                 const std::string &name,
                                 bool *value,
                                 std::function<void(bool)> on_change = nullptr);
    void makeUI();
ui::UIElementId makeSettings();

private:
    PostOffice &m_messenger;
    Assets &m_assets;
    Renderer &m_window;
    LayersHolder m_layers;

    Scheduler m_scheduler;

    ui::UI m_ui;

    std::array<IconButton, 1> m_buttons;
    std::array<TextContent, 1> m_texts;

    std::array<SliderContent, 10> m_sliders;
    std::size_t m_slider_count = 0;

    std::array<CheckBoxContent, 10> m_check_boxes;
    std::size_t m_checkbox_count = 0;

};
