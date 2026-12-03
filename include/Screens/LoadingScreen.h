#pragma once

#include <atomic>

#include "Screen.h"
#include "DrawLayer.h"
#include "Assets.h"
#include "PostOffice.h"
#include "PostBox.h"

struct AssetLoadedEvent
{
    std::string current_asset_type;
    float percentage_loaded;
    bool finished;
};
extern std::string current_asset_type;
extern std::atomic<float> percentage_loaded;
extern std::atomic<bool> loading_finished;

class LoadingScreen : public Screen
{
public:
    LoadingScreen(Renderer &window, Assets &asset, PostOffice &messenger);

    void handleEvent(const SDL_Event &event) final;
    void update(float dt) final;
    void draw(Renderer &window) final;

private:
    PostOffice &m_messenger;

    Assets &m_assets;
    Renderer &m_window;
    LayersHolder m_layers;

    ShaderProgramHolder m_loading_shaders;
};
