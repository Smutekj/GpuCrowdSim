#include "LoadingScreen.h"

#include <PostEffects.h>
#include <BlurredRect.h>

#include "Menu/UIButtons.h"
#include "Bindings/Bridge.h"
#include "Animation.h"

std::string current_asset_type;
std::atomic<float> percentage_loaded = 0.f;
std::atomic<bool> loading_finished = false;

LoadingScreen::LoadingScreen(Renderer &window, Assets &assets, PostOffice &messenger)
    : m_messenger(messenger),
      m_assets(assets),
      m_window(window)
{
    Vec2 win_size = window.getTargetSize();

    TextureOptions options;
    options.wrap_x = TexWrapParam::ClampEdge;
    options.wrap_y = TexWrapParam::ClampEdge;
    options.mag_param = TexMappingParam::Linear;
    options.min_param = TexMappingParam::Linear;
    options.internal_format = TextureFormat::R11G11B10F;
    options.format = TextureFormat::RGB;
    options.data_type = TextureDataTypes::HalfFloat;

    std::filesystem::path shaders_directory = std::string{RESOURCES_DIR} + "Shaders/";
    s_loading_shader.pushShader(std::filesystem::path{shaders_directory / "general/blurredRect.vert"},
                                ShaderType::Vertex);
    s_loading_shader.pushShader(std::filesystem::path{shaders_directory / "ui/loadBar.frag"},
                                ShaderType::Fragment);
    s_loading_shader.linkShaders();

    // auto &bloom_layer = m_layers.addLayer("Bloom", 0, options, win_size.x, win_size.y, 1);
    // bloom_layer.setBackground({0, 0, 0, 0});
    // bloom_layer.m_canvas.registerDrawable<BlurredRect>();
    // bloom_layer.addEffect(std::make_unique<BloomPhysical>(win_size.x, win_size.y, options));

    window.registerDrawable<BlurredRect>();
}

void LoadingScreen::handleEvent(const SDL_Event &event)
{
    auto mouse_pos = m_window.getMouseInWorld();
}

void LoadingScreen::update(float dt)
{
}

void LoadingScreen::draw(Renderer &window)
{
    window.m_view = window.getDefaultView();
    auto win_size = window.getTargetSize();

    //! draw grey background;
    RectangleSimple r({0.1, 0.1, 0.1, 1.0});
    r.setPosition(win_size / 2.f);
    r.setScale(win_size);
    window.drawRectangle(r);
    window.drawAll();

    Vec2 load_bar_size = {win_size.x * 0.69, win_size.x * 0.069};
    Vec2 load_bar_center = win_size / 2.f;

    // window.drawRectangle(load_bar);
    // m_layers.clearAllLayers();
    // m_layers.setView(window.m_view);
    // BlurredRect load_bar;
    // load_bar.pos = win_size / 2.f;
    // load_bar.scale = load_bar_size / 2.f;
    // load_bar.corner_radius = 0.1;
    // load_bar.blur = percentage_loaded;
    // m_layers.getCanvas("Bloom").drawBatched(load_bar, TextureArray{}, &s_loading_shader);
    // m_layers.drawInto(window);
    // window.drawAll();

    // window.drawBatched(load_bar, TextureArray{}, &s_loading_shader);
    // window.drawAll();
};

static void drawCentered(std::vector<std::unique_ptr<UIButtonI>> &buttons,
                         float y_pos, float margin, Renderer &window, Assets &assets)
{
    auto win_size = window.getTargetSize();
    //! find total size
    float total_height = std::accumulate(buttons.begin(), buttons.end(), 0.f, [&](float height, auto &button_p)
                                         { return height + button_p->getScale().y * 2.f; });
    total_height += (buttons.size() - 1) * margin;

    float x_pos = win_size.x / 2.f;
    for (auto &button_p : buttons)
    {
        button_p->setPosition(x_pos, y_pos);
        button_p->draw(window, assets);
        y_pos += button_p->getScale().y * 2.f + margin;
    }
}