
#include "PauseScreen.h"

#include "BlurredRect.h"

PauseScreen::PauseScreen(Renderer &window,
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

    makeUI();
}

void PauseScreen::handleEvent(const SDL_Event &event)
{
    auto mouse_pos = m_window.getMouseInWorld();

    m_ui.handleEvent(event);
}
void PauseScreen::update(float dt)
{
    m_scheduler.update(dt);
    m_ui.applyLayout(dt);
}

void PauseScreen::draw(Renderer &window)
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

void PauseScreen::makeUI()
{
    m_ui.get(0).size = m_window.getTargetSize();

    m_ui.get(0).layout = ui::LayoutStrategy{
        .direction = ui::LayoutDirection::Column,
        .arrangement = ui::Arrangement::Center,
        .alignment = ui::Alignment::Center,
    };

    m_ui.get(0).padding = {0, 100};

    auto buttons_row_id = m_ui.addElementToBack(0);
    auto pause_message_id = m_ui.addElementToBack(0);

    m_texts[0] = {Text{m_assets.fonts.at("Moonhouse").get(), "Game Paused"}};
    m_texts[0].text.m_glow_color = {0, 255, 255, 255};
    m_texts[0].text.m_color = {255, 255, 255, 255};
    auto &pause_message = m_ui.get(pause_message_id);
    pause_message.size_strategy_x = ui::ParentWidthRatio{1.f};
    pause_message.size_strategy_y = ui::AbsoluteLength{100.f};
    pause_message.position = ui::ParentAnchor{.type = ui::AnchorPosition::TopCenter};
    pause_message.content = &m_texts[0];
    pause_message.draw = drawText;

    //! buttons
    bool wide_screen = m_window.getTarget().getAspect() < 1.f;
    auto &buttons_row = m_ui.get(buttons_row_id);
    buttons_row.layout.direction = ui::LayoutDirection::Column;
    buttons_row.layout.arrangement = ui::Arrangement::Center;
    buttons_row.size_strategy_x = ui::ParentWidthRatio{1.f};
    buttons_row.size_strategy_y = ui::WrapContent{};

    // m_buttons = {
    //     IconButton{"Quit",
    //                m_assets.atlases.getSprite("CloseIcon"),
    //                [this]()
    //                {
    //                    m_ui.addAnimation(0, ui::makeDisappearTopAnim(0.69));
    //                    auto switch_screen = [this]()
    //                    { m_messenger.send(StateChangeEvent{.type = StateChangeEventType::Shop});
    //                    m_scheduler.runDelayed(switch_screen, 0.69);
    //                }},
    //     IconButton{"Settings",
    //                m_assets.atlases.getSprite("SettingsIcon"),
    //                [this]()
    //                {
    //                    m_ui.addAnimation(0, ui::makeDisappearTopAnim(0.69));
    //                    auto switch_screen = [this]()
    //                    { m_messenger.send(ChangeGameStateEvent::Settings); };
    //                    m_scheduler.runDelayed(switch_screen, 0.69);
    //                }},
    //     IconButton{"Resume",
    //                m_assets.atlases.getSprite("PlayIcon"),
    //                [this]()
    //                {
    //                    m_ui.addAnimation(0, ui::makeDisappearTopAnim(0.69));
    //                    auto switch_screen = [this]()
    //                    { m_messenger.send(ChangeGameStateEvent::Resume); };
    //                    m_scheduler.runDelayed(switch_screen, 0.69);
    //                }}};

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
        ui::UIElementId button_id = m_ui.addElementToBack(buttons_row_id);
        m_ui.get(button_id).size_strategy_x = ui::AbsoluteLength{400};
        m_ui.get(button_id).size_strategy_y = ui::AbsoluteLength{100};
        m_ui.get(button_id).layout.margin = {25, 25};
        m_ui.get(button_id).content = &m_buttons[i];
        m_ui.get(button_id).draw = drawIconButton;
        m_ui.addListener(button_id, click_listener);
    }
}

void PauseScreen::activate()
{
    m_ui.addAnimation(0, ui::makeAppearFromTopAnim(0.69));
}
