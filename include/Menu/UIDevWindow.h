#pragma once

#include <memory>
#include <string>
#include <vector>

#include <SDL2/SDL_events.h>

class Window;
class UIWindow
{
public:
    virtual ~UIWindow() = default;
    virtual void draw() = 0;

    bool is_open = false;
    float x_pos;
    float y_pos;
    float width;
    float height;
};

class DevUI
{
public:
    DevUI(Window &window);
    ~DevUI();

    bool handleEvent(const SDL_Event &event);
    void draw();

    void addWindow(std::string id, std::shared_ptr<UIWindow> p_window);

public:
    std::vector<std::shared_ptr<UIWindow>> m_windows;
};