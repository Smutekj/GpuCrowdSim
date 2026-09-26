#include "SettingsScreen.h"

#include "Utils/Logging.h"
#include "BlurredRect.h"

#include "PlayerState.h"
#include "Settings.h"
#include "Bindings/Bridge.h"
#include "Utils/RandomTools.h"
#include "SoundSystem.h"

SettingsScreen::SettingsScreen(Renderer &window,
                               Assets &assets,
                               PostOffice &messenger)
    : m_messenger(messenger),
      m_assets(assets),
      m_window(window),
      m_ui(window.getTarget())
{
    auto win_size = m_window.getTargetSize();
    std::filesystem::path shaders_directory = std::string{RESOURCES_DIR} + "Shaders/";
    m_layers.addLayer("Window", 2, {}, win_size.y, win_size.x);
    m_layers.getCanvas("Window").setShadersPath(shaders_directory);
    m_layers.getCanvas("Window").registerDrawable<BlurredRect>();
    m_layers.getCanvas("Window").addShader("roundedRect", "general/blurredRect.vert", "general/roundedRect.frag");
    m_layers.getCanvas("Window").addShader("skewedRoundedRect", "general/blurredRect.vert", "general/skewedRoundedRect.frag");

    bridge::notifySyncSettings();
    
    makeUI();
}

void SettingsScreen::handleEvent(const SDL_Event &event)
{
    auto mouse_pos = m_window.getMouseInWorld();

    m_ui.handleEvent(event);
}
void SettingsScreen::update(float dt)
{
    m_scheduler.update(dt);
    m_ui.applyLayout(dt);
}

void SettingsScreen::draw(Renderer &window)
{
    window.m_view = window.getDefaultView();
    auto win_size = window.getTargetSize();

    //! draw transparent background;
    // RectangleSimple background({0.0, 0.0, 0.0, 0.9});
    // Sprite background = m_assets.atlases.getSprite("Space2");
    // background.setPosition(win_size / 2.f);
    // background.m_tex_rect.height = background.m_tex_rect.width * m_window.getTarget().getAspect();
    // background.setScale(win_size);
    // window.drawSprite(background);
    // window.drawAll();

    m_layers.clearAllLayers();
    m_layers.setView(window.m_view);
    ui::DrawParams params = {m_layers, m_window, m_assets, win_size, {0, 0}};
    m_ui.draw(params);
    m_layers.drawInto(window);

    // m_ui.drawBoundingBoxes(m_window, m_assets);

    window.drawAll();
};

void SettingsScreen::makeUI()
{
    m_slider_count = 0;
    m_checkbox_count = 0;

    m_ui.get(0).size = m_window.getTargetSize();

    m_ui.get(0).layout = ui::LayoutStrategy{
        .direction = ui::LayoutDirection::Column,
        .arrangement = ui::Arrangement::Front,
        .alignment = ui::Alignment::Center,
    };
    m_ui.get(0).padding = {10, 80};

    ui::UIElementId nav_row_id = m_ui.addElementToBack(0);
    ui::UIElementId pause_message_id = m_ui.addElementToBack(nav_row_id);
    makeSettings();

    m_texts[0] = {Text{m_assets.fonts.at("Moonhouse").get(), "Settings"}};
    m_texts[0].text.m_glow_color = {0, 255, 255, 255};
    m_texts[0].position = ui::AnchorPosition::CenterRight;
    auto &pause_message = m_ui.get(pause_message_id);
    pause_message.size_strategy_x = ui::ParentWidthRatio{1.f};
    pause_message.size_strategy_y = ui::AbsoluteLength{100.f};
    pause_message.position = ui::ParentAnchor{.type = ui::AnchorPosition::CenterRight};
    pause_message.content = &m_texts[0];
    pause_message.draw = drawText;

    //! buttons
    bool wide_screen = m_window.getTarget().getAspect() < 1.f;
    auto &nav_row = m_ui.get(nav_row_id);
    nav_row.layout.direction = ui::LayoutDirection::Row;
    nav_row.layout.arrangement = ui::Arrangement::Front;
    nav_row.layout.margin.y = 40;
    nav_row.size_strategy_x = ui::ParentWidthRatio{0.9f};
    nav_row.size_strategy_y = ui::ParentHeightRatio{0.08f};
    nav_row.draw = drawBottomSeparatorSmall;

    m_buttons = {
        IconButton{"Resume",
                   m_assets.atlases.getSprite("PlayIcon"),
                   [this]()
                   {
                       m_messenger.send(StateChangeEvent{.type = StateChangeEventType::Resume});
                   }},
    };

    ui::EventListener click_listener;
    click_listener.callback = ui::MouseButtonDownCallback{
        [](const SDL_MouseButtonEvent &event, ui::UIElement &el, utils::Vector2f mouse_pos, void *data)
        {
            auto &content = *(IconButton *)(el.content);
            content.on_click();
            return ui::EventListenerResult::ConsumeEvent;
        }};

    for (std::size_t i = 0; i < m_buttons.size(); ++i)
    {
        ui::UIElementId button_id = m_ui.addElementToBack(nav_row_id);
        m_ui.get(button_id).size_strategy_x = ui::AbsoluteLength{300};
        m_ui.get(button_id).size_strategy_y = ui::AbsoluteLength{80};
        m_ui.get(button_id).layout.margin = {25, 25};
        m_ui.get(button_id).content = &m_buttons[i];
        m_ui.get(button_id).draw = drawIconButton;
        m_ui.addListener(button_id, click_listener);
    }
}

ui::UIElementId SettingsScreen::makeSlider(ui::UIElementId parent_id,
                                           const std::string &name,
                                           float value,
                                           float min,
                                           float max,
                                           std::function<void(float)> on_change,
                                           int fixed_ticks_count)
{
    assert(m_slider_count < m_sliders.size());
    SliderContent *content = &m_sliders.at(m_slider_count);
    m_slider_count++;
    *content = SliderContent{
        .value = value,
        .min = min,
        .max = max,
        .text = Text{m_assets.fonts.at("MoonhouseSmall").get(), name},
        .id = name,
        .on_change = on_change,
        .fixed_ticks_count = fixed_ticks_count,
    };

    ui::UIElementId slider_row_id = m_ui.addElementToBack(parent_id);
    ui::UIElementId slider_text_id = m_ui.addElementToBack(slider_row_id);
    ui::UIElementId slider_id = m_ui.addElementToBack(slider_row_id);
    auto &slider_row = m_ui.get(slider_row_id);
    slider_row.layout.direction = ui::LayoutDirection::Row;
    slider_row.size_strategy_y = ui::ParentHeightRatio{0.06f};
    slider_row.size_strategy_x = ui::ParentWidthRatio{1.f};
    slider_row.draw = drawBottomSeparatorSmall;
    slider_row.layout.margin.y = 10;

    auto &slider_text = m_ui.get(slider_text_id);
    slider_text.size_strategy_x = ui::ParentWidthRatio{0.6f};
    slider_text.size_strategy_y = ui::AbsoluteLength{36.f};
    slider_text.content = content;
    slider_text.draw = [](const ui::UIElement &el, ui::DrawParams &params)
    {
        auto &content = *(SliderContent *)(el.content);

        Renderer &canvas = params.layers.getCanvas("Window");
        int value = (int)content.value;
        content.text.setText(content.id + ": " + std::to_string((int)(content.value)));
        content.text.setPosition(el.pos + el.padding);
        content.text.m_depth = (float)params.depth;
        canvas.drawText2(content.text);
    };

    ui::UIElement &slider = m_ui.get(slider_id);
    slider.size_strategy_x = ui::ParentWidthRatio{0.4f};
    slider.size_strategy_y = ui::ParentHeightRatio{0.9f};
    slider.content = content;
    slider.draw = [](const ui::UIElement &el, ui::DrawParams &params)
    {
        auto &content = *(SliderContent *)(el.content);

        float value_ratio = std::clamp((content.value - content.min) / (content.max - content.min), 0.f, 1.f);

        utils::Vector2f slider_rect_size = {25, 50};
        Renderer &canvas = params.layers.getCanvas("Window");

        utils::Vector2f center = el.getCenter();
        utils::Vector2f size = el.getContentSize();
        float pos_x = center.x - size.x / 2.f + size.x * value_ratio;

        RectangleSimple line;
        line.setPosition(center);
        line.setScale(size.x, slider_rect_size.x / 6.f);
        line.m_color = {1, 1, 1, 1};
        line.depth = (float)params.depth - 0.2f;
        canvas.drawRectangle(line, "smoothLine");

        BlurredRect r;
        r.scale = slider_rect_size / 2.f;
        r.pos.y = center.y;
        r.corner_radius = 0.2f;
        r.depth = (float)params.depth;

        //! draw ticks
        int tick_count = 6;
        r.scale *= 0.25;
        r.outline_width = r.scale.y * 0.25f;
        r.outline_color = {1, 1, 1, 1};
        r.fill_color = {1, 1, 1, 1};

        r.pos.x = el.pos.x;
        canvas.drawBatched(r, "roundedRect");
        r.pos.x = el.pos.x + el.size.x;
        canvas.drawBatched(r, "roundedRect");

        r.scale *= 0.65f;
        r.outline_width = r.scale.y * 0.25f;
        for (int i = 1; i < tick_count; ++i)
        {
            value_ratio = (float)i / (float)tick_count;
            r.pos.x = center.x - size.x / 2.f + size.x * value_ratio;
            canvas.drawBatched(r, "roundedRect");
        }

        r.pos.x = pos_x;
        r.scale = slider_rect_size / 2.f;
        r.outline_width = r.scale.y * 0.70f;
        r.outline_color = {0, 1, 1, 1};
        r.fill_color = {0, 1, 1, 1};
        canvas.drawBatched(r, "roundedRect");
    };

    ui::EventListener click_listener;
    click_listener.callback = ui::MouseClickCallback{
        [](const SDL_MouseButtonEvent &event, ui::UIElement &el, utils::Vector2f mouse_pos, void *data)
        {
            auto &content = *(SliderContent *)(el.content);
            content.value = content.getValue(mouse_pos, el);
            content.on_change(content.value);
            return ui::EventListenerResult::ConsumeEvent;
        }};

    ui::EventListener motion_listener;
    motion_listener.callback = ui::MouseMotionCallback{
        [](const SDL_MouseMotionEvent &event, ui::UIElement &el, utils::Vector2f mouse_pos, void *data)
        {
            auto &content = *(SliderContent *)(el.content);
            if (el.focused && el.mouse_held)
            {
                content.value = content.getValue(mouse_pos, el);
                content.on_change(content.value);
            }
            return ui::EventListenerResult::Pass;
        }};
    m_ui.addListener(slider_id, motion_listener);
    m_ui.addListener(slider_id, click_listener);

    return slider_id;
}

ui::UIElementId SettingsScreen::makeSlider(ui::UIElementId parent,
                                           const std::string &name,
                                           float *value,
                                           float min,
                                           float max,
                                           std::function<void(float)> on_change,
                                           int fixed_ticks_count)
{
    std::function<void(float)> on_change_with_value = [on_change, value](float new_value)
    {
        *value = new_value;
        on_change(new_value);
    };
    return makeSlider(parent, name, *value, min, max, on_change_with_value, fixed_ticks_count);
}

ui::UIElementId SettingsScreen::makeCheckBox(ui::UIElementId parent_id,
                                             const std::string &name,
                                             bool *value,
                                             std::function<void(bool)> on_change)
{
    assert(m_slider_count < m_sliders.size());
    CheckBoxContent *content = &m_check_boxes.at(m_checkbox_count);
    m_checkbox_count++;

    auto [container_row, container_row_id] = m_ui.addElementToBack2(parent_id);
    auto [text, text_id] = m_ui.addElementToBack2(container_row_id);
    auto [box, box_id] = m_ui.addElementToBack2(container_row_id);
    container_row.layout.direction = ui::LayoutDirection::Row;
    container_row.layout.arrangement = ui::Arrangement::Front;
    container_row.size_strategy_y = ui::ParentHeightRatio{0.06f};
    container_row.size_strategy_x = ui::ParentWidthRatio{1.f};
    container_row.draw = drawBottomSeparatorSmall;
    container_row.layout.margin.y = 10;

    text.size_strategy_x = ui::ParentWidthRatio{0.6f};
    text.size_strategy_y = ui::AbsoluteLength{36.f};
    text.content = content;
    text.draw = [](const ui::UIElement &el, ui::DrawParams &params)
    {
        auto &content = *(CheckBoxContent *)(el.content);

        Renderer &canvas = params.layers.getCanvas("Window");
        content.text.setText(content.id);
        content.text.setPosition(el.pos + el.padding);
        canvas.drawText2(content.text);
    };

    box.position = ui::ParentAnchor{.type = ui::AnchorPosition::CenterRight};
    box.size_strategy_x = ui::ForceAspect{1.f / 3.f};
    box.size_strategy_y = ui::ParentHeightRatio{0.9f};
    box.content = content;
    box.draw = [](const ui::UIElement &el, ui::DrawParams &params)
    {
        auto &content = *(CheckBoxContent *)(el.content);

        utils::Vector2f slider_rect_size = el.size;
        Renderer &canvas = params.layers.getCanvas("Window");

        utils::Vector2f center = el.getCenter();
        utils::Vector2f size = el.getContentSize();

        BlurredRect r;
        r.scale = slider_rect_size / 2.f;
        r.pos = el.getCenter();
        r.scale = slider_rect_size / 2.f;
        r.corner_radius = 0.5f;
        r.outline_width = r.scale.y * 0.5f;
        r.fill_color = {0.4, 0.4, 0.4, 1};
        r.outline_color = {1, 1, 1, 1};
        r.depth = (float)(params.depth - 0.1f);
        canvas.drawBatched(r, "roundedRect");

        float circle_radius = slider_rect_size.y * 0.7f / 2.f;
        float point_range = slider_rect_size.x - 2 * circle_radius - 2 * r.outline_width;
        float dx = point_range * (content.anim_x - 0.5);
        r.pos = {el.getCenter().x + dx, el.getCenter().y};
        r.fill_color = {0.7, 0.7, 0.7, 1};
        r.outline_color = {1, 1, 1, 1};
        r.scale = {circle_radius};
        r.depth = (float)(params.depth);
        canvas.drawBatched(r, "roundedRect");
        if (el.mouse_hovered)
        {
            r.fill_color = {0, 0, 0, 0};
            r.outline_color = {2, 2, 2, 1};
            params.layers.getCanvas("Window").drawBatched(r, "roundedRect");
        }
    };

    ui::EventListener click_listener;
    click_listener.callback = ui::MouseClickCallback{
        [](const SDL_MouseButtonEvent &event, ui::UIElement &el, utils::Vector2f mouse_pos, void *data)
        {
            auto &content = *(CheckBoxContent *)(el.content);
            *content.value = !(*content.value);
            content.on_change(*content.value);

            content.anim_start = content.anim_x;

            ui::AnimationComponent anim;
            anim.animation = [](ui::AnimationComponent &comp, ui::UIElement &el, float dt, double time)
            {
                auto &content = *(CheckBoxContent *)(el.content);
                float duration = 0.25f;
                float x = time / duration;
                bool is_on = *content.value;
                content.anim_x = std::lerp(content.anim_start, (float)is_on, x);

                return time < duration;
            };

            content.p_ui->removeAnimation(content.anim_id, el.animation_head_id);
            content.anim_id = content.p_ui->addAnimation(content.el_id, anim);

            return ui::EventListenerResult::ConsumeEvent;
        }};

    m_ui.addListener(box_id, click_listener);

    *content = CheckBoxContent{
        .value = value,
        .el_id = box_id,
        .p_ui = &m_ui,
        .anim_x = *value ? 1.f : 0.f,
        .text = Text{m_assets.fonts.at("MoonhouseSmall").get(), name},
        .id = name,
        .on_change = on_change};

    LOGI("Checkbox name: %s \n anim: %f\n Value: %d", name.c_str(), content->anim_x, *content->value);
    return box_id;
}

ui::UIElementId SettingsScreen::makeSettings()
{
    auto [container, container_id] = m_ui.addElementToBack2(0);
    container.layout.direction = ui::LayoutDirection::Column;
    container.layout.arrangement = ui::Arrangement::Front;
    container.size_strategy_x = ui::ParentWidthRatio{0.9f};
    container.size_strategy_y = ui::ParentHeightRatio{0.9f};

    auto on_volume_change = [](float new_value)
    {
        SoundSystem::setMusicVolume(new_value / 100.f);
        bridge::notifySaveSettings();
    };
    auto on_music_toggle = [](bool new_value)
    {
        SoundSystem::setMusicState(new_value);
        bridge::notifySaveSettings();
    };
    auto on_effects_change = [](float new_value)
    {
        SoundSystem::setEffectsVolume(new_value / 100.f);
        bridge::notifySaveSettings();
    };
    auto on_effects_toggle = [](bool new_value)
    {
        SoundSystem::setEffectsState(new_value);
        bridge::notifySaveSettings();
    };
    auto on_bloom_toggle = [](bool new_value)
    {
        g_game_settings.bloom_on = new_value;
        bridge::notifySaveSettings();
    };
    auto on_settings_changed = [](auto new_value)
    {
        bridge::notifySaveSettings();
    };

    makeSlider(container_id, "Buttons Size", &g_game_settings.button_size, 0.5f, 2.f, on_settings_changed, 20);
    makeCheckBox(container_id, "Bloom", &g_game_settings.bloom_on, on_bloom_toggle);
    makeSlider(container_id, "Resolution", &g_game_settings.resolution_scale, 0.5f, 1.f, on_settings_changed, 6);
    makeSlider(container_id, "Game Speed", &g_game_settings.speed, 0.5f, 1.f, on_settings_changed, 20);
    makeCheckBox(container_id, "Vibrations", &g_game_settings.haptic, on_settings_changed);

    makeSlider(container_id, "Music Volume", g_sound_settings.music_volume, 0.f, 100.f, on_volume_change, 100);
    makeCheckBox(container_id, "Music ", &g_sound_settings.music_on, on_music_toggle);
    makeSlider(container_id, "Effects Volume", g_sound_settings.effects_volume, 0.f, 100.f, on_effects_change, 100);
    makeCheckBox(container_id, "Effects ", &g_sound_settings.effects_on, on_effects_toggle);

    return container_id;
}