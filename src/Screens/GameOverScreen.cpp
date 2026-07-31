#include "GameOverScreen.h"

#include <PostEffects.h>
#include <BlurredRect.h>

#include "Utils/RandomTools.h"
#include "Menu/UIButtons.h"
#include "Bindings/Bridge.h"
#include "Animation.h"

GameOverScreen::GameOverScreen(Renderer &window,
                               Assets &assets,
                               PostOffice &messenger,
                               GameOverEvent game_result)
    : m_messenger(messenger),
      m_assets(assets),
      m_window(window),
      m_game_result(game_result),
      m_ui(window.getTarget()),
      m_stats(game_result.stats)
{

    auto firework_updater = [](Particle &p, float dt)
    {
        p.scale = 5.f * (p.life_time - p.time) / p.life_time;
        p.vel += p.acc * dt;
        p.pos += p.vel * dt;
    };

    static std::vector<Color> colors = {
        Color(3, 2, 0, 1),
        Color(0.2, 2, 1, 1),
        Color(2, 0.5, 3, 1),
    };

    Vec2 win_size = window.getTargetSize();

    m_layers.addLayer("WindowBackground", 0, {}, win_size.y, win_size.x);
    m_layers.addLayer("Window", 2, {}, win_size.y, win_size.x);
    m_layers.getCanvas("Window").registerDrawable<BlurredRect>();
    std::filesystem::path shaders_directory = std::string{RESOURCES_DIR} + "Shaders/";
    m_layers.getCanvas("Window").setShadersPath(shaders_directory);
    m_layers.getCanvas("Window").addShader("roundedRect", "blurredRect.vert", "roundedRect.frag");
    m_layers.getCanvas("Window").addShader("blurredRect", "blurredRect.vert", "blurredRect2.frag");
    m_layers.getCanvas("Window").addShader("skewedRoundedRect", "blurredRect.vert", "skewedRoundedRect.frag");
    m_layers.getCanvas("Window").addShader("fuelBar", "basicinstanced.vert", "fuelBar.frag");
    m_layers.getCanvas("Window").addShader("smoothLine", "basic.vert", "smoothLine.frag");

    TextureOptions options;
    options.wrap_x = TexWrapParam::ClampEdge;
    options.wrap_y = TexWrapParam::ClampEdge;
    options.mag_param = TexMappingParam::Linear;
    options.min_param = TexMappingParam::Linear;
    options.internal_format = TextureFormat::R11G11B10F;
    options.format = TextureFormat::RGB;
    options.data_type = TextureDataTypes::HalfFloat;

    auto &bloom_layer = m_layers.addLayer("Bloom", 6, options, win_size.y, win_size.x, 1);
    bloom_layer.setBackground({0, 0, 0, 0});
    bloom_layer.m_canvas.m_blend_factors = {
        BlendFactor::One,
        BlendFactor::One,
        BlendFactor::One,
        BlendFactor::Zero};
    bloom_layer.m_canvas.setShadersPath(shaders_directory);
    bloom_layer.m_canvas.addShader("gradientSquare", "basictex.vert", "gradientY.frag");
    bloom_layer.addEffect(std::make_unique<BloomPhysical>(win_size.x, win_size.y, 2, options));
    bloom_layer.m_canvas.registerDrawable<BlurredRect>();
    bloom_layer.m_canvas.addShader("roundedRect", "blurredRect.vert", "roundedRect.frag");

    makeUI();
}

void GameOverScreen::handleEvent(const SDL_Event &event)
{
    auto mouse_pos = m_window.getMouseInWorld();

    m_ui.handleEvent(event);
}
void GameOverScreen::update(float dt)
{
    m_scheduler.update(dt);

    m_ui.applyLayout(dt);
}

void GameOverScreen::draw(Renderer &window)
{
    window.m_view = window.getDefaultView();
    auto win_size = window.getTargetSize();

    //! draw grey background;
    // RectangleSimple background({0.0, 0.0, 0.0, 0.9});
    Sprite background = m_assets.atlases.getSprite("Space2");
    background.setPosition(win_size / 2.f);
    background.m_tex_rect.height = background.m_tex_rect.width * m_window.getTarget().getAspect();
    background.setScale(win_size);
    window.drawSprite(background);
    window.drawAll();

    m_layers.clearAllLayers();
    m_layers.setView(window.m_view);
    ui::DrawParams params = {m_layers, m_assets, win_size, {0, 0}};
    m_ui.drawRecursion(window, params);
    m_layers.drawInto(window);

    // m_ui.drawBoundingBoxes(m_window, m_assets);

    window.drawAll();
};

void GameOverScreen::makeUI()
{
    m_ui.get(0).size = m_window.getTargetSize();

    m_ui.get(0).layout = ui::LayoutStrategy{
        .direction = ui::LayoutDirection::Column,
        .arrangement = ui::Arrangement::Center,
        .alignment = ui::Alignment::Center,
    };

    auto buttons_row_id = m_ui.addElementToBack(0);
    auto stats_table_id = m_ui.addElementToBack(0);
    auto record_message_id = m_ui.addElementToBack(0);
    auto gameover_message_id = m_ui.addElementToBack(0);

    struct GameOverContent
    {
        std::string reason;
    };
    static GameOverContent s_gameover_content = {.reason = m_game_result.reason};
    auto &gameover = m_ui.get(gameover_message_id);
    gameover.size = {200, 200};
    gameover.content = &s_gameover_content;
    gameover.draw = [](const ui::UIElement &el, ui::DrawParams &params)
    {
        assert(el.content);
        GameOverContent &content = *(GameOverContent *)el.content;

        Vec2 center = el.getCenter();
        Text t(params.assets.fonts.at("Moonhouse").get());
        t.setText("Game Over");
        t.setScale(1.5f, 1.5f);
        t.centerAround(center);
        t.m_color = {255, 255, 255, 255};
        t.m_glow_color = {0, 255, 255, 0};
        params.layers.getCanvas("Window").drawText2(t);
        t.m_glow_color.a = 255;
        params.layers.getCanvas("WindowBackground").drawText2(t);

        t.setText(content.reason);
        t.centerAround({center.x, center.y - 2 * t.getBoundingBox().height});
        t.m_glow_color.a = 0;
        params.layers.getCanvas("Window").drawText2(t);
        t.m_glow_color.a = 255;
        params.layers.getCanvas("WindowBackground").drawText2(t);
    };

    auto &stats_el = m_ui.get(stats_table_id);
    m_stats_el = &stats_el;
    stats_el.layout = ui::LayoutStrategy{
        .direction = ui::LayoutDirection::Column,
        .arrangement = ui::Arrangement::Front,
        .alignment = ui::Alignment::Center,
    };
    stats_el.size_strategy_x = ui::ParentWidthRatio{0.8f};
    stats_el.size_strategy_y = ui::ParentHeightRatio{0.6f};
    stats_el.scrollable = true;
    stats_el.position = ui::AbsoluteOffset{
        .offset_x = ui::WindowWidthRatio{1.f},
        .offset_y = ui::AbsoluteLength{0.f},
    };
    stats_el.pos = {m_window.getTargetSize().x, 0};

    auto &record_el = m_ui.get(record_message_id);
    m_record_el = &record_el;
    record_el.layout.direction = ui::LayoutDirection::Column;
    record_el.layout.arrangement = ui::Arrangement::Center;
    record_el.layout.alignment = ui::Alignment::Center;
    record_el.size_strategy_x = ui::ParentWidthRatio{0.8f};
    record_el.size_strategy_y = ui::ParentHeightRatio{0.6f};
    record_el.content = &m_record_content;
    // record_el.layout.direction = ui::LayoutDirection::Column;

    auto draw_record = [](const ui::UIElement &el, ui::DrawParams &params)
    {
        TextContent &content = *(TextContent *)el.content;

        Vec2 center = el.getCenter();
        Text t(params.assets.fonts.at("Moonhouse").get());
        t.setText(content.top_text);
        t.setScale(content.scale, content.scale);
        t.centerAround({center.x, center.y + t.getBoundingBox().height / 2.f});
        t.m_color = {255, 255, 255, 255};
        t.m_glow_color = {0, 255, 0, 0};
        params.layers.getCanvas("Window").drawText2(t);
        t.m_glow_color.a = 255;
        t.m_color.a = 0;
        params.layers.getCanvas("WindowBackground").drawText2(t);

        t.setText(std::to_string(content.record) + " km");
        t.centerAround({center.x, center.y - t.getBoundingBox().height});
        t.m_color.a = 255;
        t.m_glow_color.a = 0;
        params.layers.getCanvas("Window").drawText2(t);
        t.m_color.a = 0;
        t.m_glow_color = {0, 255, 0, 255};
        params.layers.getCanvas("WindowBackground").drawText2(t);
    };
    auto draw_outlined_text = [](const ui::UIElement &el, ui::DrawParams &params)
    {
        TextContent &content = *(TextContent *)el.content;

        Vec2 center = el.getCenter();
        Text t(params.assets.fonts.at("Moonhouse").get());
        t.setText(content.top_text);
        t.setScale(content.scale, content.scale);
        t.centerAround({center.x, center.y + t.getBoundingBox().height / 2.f});
        t.m_color = {255, 255, 255, 255};
        t.m_glow_color = content.outline_color;
        t.m_glow_color.a = 0;
        params.layers.getCanvas("Window").drawText2(t);
        t.m_glow_color.a = 255;
        t.m_color.a = 0;
        params.layers.getCanvas("WindowBackground").drawText2(t);
    };

    ui::AnimationComponent anim;
    anim.animation =
        [](ui::AnimationComponent &comp, ui::UIElement &el, float dt, double time)
    {
        TextContent &content = *(TextContent *)el.content;
        if (time < 0.7)
        {
            content.scale = (time / 0.7) * 2.2;
        }
        else
        {
            content.scale = 2.2 - (time - 0.7) / 0.3 * 0.3;
        }
        return time < 1.f;
    };
    //! new record reached
    if (m_stats.distance >= g_achievements.max_distance)
    {
        m_record_content.top_text = "New Record!";
        m_record_content.record = m_stats.distance;
        record_el.draw = draw_record;
        m_ui.addAnimation(record_message_id, anim);
    }
    else
    {
        m_texts[0].top_text = "You have reached";
        m_texts[1].top_text = std::to_string((int)m_stats.distance) + " km";
        m_texts[2].top_text = "Best Distance";
        m_texts[3].top_text = std::to_string((int)g_achievements.max_distance) + " km";
        for (int i = m_texts.size() - 1; i >= 0; --i)
        {
            ui::UIElementId record_el_text1id = m_ui.addElementToBack(record_message_id);
            auto &record_el_text1 = m_ui.get(record_el_text1id);
            record_el_text1.size_strategy_x = ui::ParentWidthRatio{1.f};
            record_el_text1.size_strategy_y = ui::AbsoluteLength{50};
            record_el_text1.content = &m_texts[i];
            record_el_text1.draw = draw_outlined_text;
            m_ui.addAnimation(record_el_text1id, anim);
        }
    }

    s_buttons_content[0] = {"Restart", [this]()
                            { m_messenger.send(ChangeGameStateEvent::RestartBasic); }};
    s_buttons_content[1] =
        {"Shop", [this]()
         {
             m_ui.addAnimation(0, ui::makeDisappearTopAnim(0.69f));
             m_scheduler.runDelayed([this]()
                                    { m_messenger.send(ChangeGameStateEvent::Shop); }, 0.7f);
         }};
    s_buttons_content[2] =
        {"Stats", [this]()
         {
             m_record_el->position = ui::AbsoluteOffset{-10000.f, 100000.f};
             m_stats_el->position = ui::LayedOut{};
             m_stats_el->pos_offset_x = ui::WindowWidthRatio{1.f};
             ui::AnimationComponent anim;
             anim.animation =
                 [](ui::AnimationComponent &comp, ui::UIElement &el, float dt, double time)
             {
                 //  RecordContent &content = *(RecordContent *)el.content;
                 el.pos_offset_x = ui::WindowWidthRatio{1.f - (float)time};
                 return time < 1.f;
             };
             m_ui.addAnimation(m_ui.getId(*m_stats_el), anim);
         }};

    //! buttons
    auto &buttons_row = m_ui.get(buttons_row_id);
    buttons_row.layout.direction = ui::LayoutDirection::Row;
    buttons_row.layout.arrangement = ui::Arrangement::Center;
    buttons_row.size_strategy_x = ui::ParentWidthRatio{1.f};
    buttons_row.size_strategy_y = ui::AbsoluteLength{100.f};
    buttons_row.layout.margin = {0, 20};

    ui::EventListener click_listener;
    click_listener.callback = ui::MouseClickCallback{
        [](const SDL_MouseButtonEvent &event, ui::UIElement &el, utils::Vector2f mouse_pos, void *data)
        {
            ButtonContent &content = *(ButtonContent *)(el.content);
            content.on_click();
            return ui::EventListenerResult::ConsumeEvent;
        }};
    auto draw_button = [](const ui::UIElement &el, ui::DrawParams &params)
    {
        ButtonContent &content = *(ButtonContent *)el.content;

        Text t(params.assets.fonts.at("Moonhouse").get());
        t.setText(content.text);
        t.setScale(1.4f, 1.4f);
        t.centerAround(el.getCenter());
        t.m_color = {255, 255, 255, 255};

        params.layers.getCanvas("Window").drawText2(t);
        t.m_glow_color = el.mouse_hovered ? ColorByte{0, 255, 0, 255} : ColorByte{0, 255, 255, 255};
        params.layers.getCanvas("WindowBackground").drawText2(t);
    };

    for (int i = 0; i < s_buttons_content.size() - 1; ++i)
    {
        ui::UIElementId button_id = m_ui.addElementToBack(buttons_row_id);
        m_ui.get(button_id).size = {200, 100};
        m_ui.get(button_id).layout.margin = {25, 0};
        m_ui.get(button_id).content = &s_buttons_content[i];
        m_ui.get(button_id).draw = draw_button;
        m_ui.addListener(button_id, click_listener);
    }

    ui::UIElementId button_id = m_ui.addElementToBack(record_message_id);
    m_ui.get(button_id).size = {200, 100};
    m_ui.get(button_id).content = &s_buttons_content[2];
    m_ui.get(button_id).draw = draw_button;
    m_ui.get(button_id).position = ui::ParentAnchor{
        .type = ui::AnchorPosition::BottomCenter};
    m_ui.addListener(button_id, click_listener);

    auto draw_overlay = [](const ui::UIElement &el, ui::DrawParams &params)
    {
        BlurredRect outline;
        outline.pos = el.getCenter();
        outline.scale = el.size * 2.f;
        outline.corner_radius = 0.0;
        outline.fill_color = Color{0.0, 0.0, 0.0, 1.0};
        outline.outline_color = {0, 1, 1, 1};
        outline.depth = (float)params.depth;

        params.layers.getCanvas("Window").drawBatched(outline, "roundedRect");
    };

    //! make ad overlay
    auto [ad_overlay, ad_overlay_id] = m_ui.addElementToBack2(0);
    ad_overlay.layout.direction = ui::LayoutDirection::Column;
    ad_overlay.layout.arrangement = ui::Arrangement::Center;
    ad_overlay.draw = draw_overlay;
    ad_overlay.size_strategy_x = ui::ParentWidthRatio{1.f};
    ad_overlay.size_strategy_y = ui::ParentHeightRatio{1.f};
    ad_overlay.position = ui::ParentAnchor{.type = ui::AnchorPosition::Center};
    m_ad_overlay_id = ad_overlay_id;

    m_ad_text = ::TextContent{.text = {m_assets.fonts.at("Moonhouse").get(), "Watch An Ad To Get Bonus?"}};
    m_ad_text.text.m_glow_color = {0, 255, 0, 255};
    m_ad_buttons[0] = {.text = "No Bonus", .on_click = [this]()
                                           {
                                               g_player_state.life_ad_played = false;
                                               m_ui.get(m_ad_overlay_id).position = ui::AbsoluteOffset{-1000000.f, -1000000.f};
                                           }};
    m_ad_buttons[1] = {.text = "500 $", .on_click = [this]()
                                        {
                                            g_player_state.life_ad_played = false;
                                            g_player_state.ad_type = AdRewardType::Coins;
                                            bridge::notifyPlayRewardAd(AdRewardType::Coins);
                                            m_ui.get(m_ad_overlay_id).position = ui::AbsoluteOffset{-1000000.f, -1000000.f};
                                        }};
    m_ad_buttons[2] = {.text = "Extra Life", .on_click = [this]()
                                             {
                                                 g_player_state.life_ad_played = true;
                                                 g_player_state.ad_type = AdRewardType::Life;
                                                 bridge::notifyPlayRewardAd(AdRewardType::Life);
                                                 m_ui.get(m_ad_overlay_id).position = ui::AbsoluteOffset{-1000000.f, -1000000.f};
                                             }};
    auto [button_row_ad, button_row_ad_id] = m_ui.addElementToBack2(ad_overlay_id);
    auto [ad_text, ad_text_id] = m_ui.addElementToBack2(ad_overlay_id);
    ad_text.size_strategy_x = ui::ParentWidthRatio{0.5f};
    ad_text.size_strategy_y = ui::AbsoluteLength{50};
    ad_text.draw = drawText;
    ad_text.content = &m_ad_text;
    button_row_ad.layout.direction = ui::LayoutDirection::Row;
    button_row_ad.layout.arrangement = ui::Arrangement::Center;
    button_row_ad.size_strategy_x = ui::ParentWidthRatio{1.0f};
    button_row_ad.size_strategy_y = ui::AbsoluteLength{100};
    std::size_t life_button_id = 0;
    for (std::size_t i = 0; i < m_ad_buttons.size(); ++i)
    {
        auto [button, button_id] = m_ui.addElementToBack2(button_row_ad_id);
        button.size_strategy_x = ui::AbsoluteLength{300};
        button.size_strategy_y = ui::AbsoluteLength{100};
        button.draw = drawButton;
        button.content = &m_ad_buttons[i];
        ui::EventListener on_yes_click;
        on_yes_click.data = &m_ad_buttons[i];
        on_yes_click.callback = ui::MouseClickCallback{
            [](const SDL_MouseButtonEvent &event, ui::UIElement &el, utils::Vector2f mouse_pos, void *data)
            {
                auto &content = *(Button *)el.content;
                content.on_click();
                return ui::EventListenerResult::ConsumeEvent;
            }};
        m_ui.addListener(button_id, on_yes_click);
        life_button_id = button_id;
    }
    if (g_player_state.life_ad_played)
    {
        m_ui.get(life_button_id).position = ui::AbsoluteOffset{-100000.f, -100000.f};
    }
}