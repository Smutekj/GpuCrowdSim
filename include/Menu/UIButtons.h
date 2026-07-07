#pragma once

#include <Transform.h>
#include <Renderer.h>
#include <Text.h>

#include <functional>
#include <any>

#include <SDL2/SDL_events.h>

#include "Utils/Scheduler.h"

class Assets;

class UIButtonI : public Transform
{
public:
    UIButtonI();
    virtual ~UIButtonI() = default;

    bool isPushed() const;
    int getFingerId() const;

    void setOnClick(std::function<void(const utils::Vector2f &)> on_click);
    void setOnRelease(std::function<void(const utils::Vector2f &)> on_release);
    void setOnMotion(std::function<void(const utils::Vector2f &, const utils::Vector2f &)> on_motion);

    Rectf getBoundingBox() const;

    void handleEvent(const SDL_Event &event, utils::Vector2f cursor_pos);
    void handleMotionEvent(utils::Vector2f init_pos, utils::Vector2f final_pos, int finger_id = 0);
    void handleReleaseEvent(utils::Vector2f touch_pos);
    bool handlePushEvent(utils::Vector2f touch_pos, int finger_id = 0);
    void draw(Renderer &canvas, Assets &assets);

    virtual void drawImpl(Renderer &canvas, Assets &assets) {};

public:
    TimedEventId anim_id = -1;
    std::function<void(UIButtonI &, Renderer &, Assets &)> m_draw;

protected:
    bool m_is_hovered = false;
    bool m_is_pushed = false;
    int m_finger_id = -1;

private:
    std::function<void(const utils::Vector2f &)> m_on_click = [](const auto &) {};
    std::function<void(const utils::Vector2f &)> m_on_release = [](const auto &) {};
    std::function<void(const utils::Vector2f &, const utils::Vector2f &)> m_on_motion = [](const auto &, const auto &) {};
};

void drawShinyRectangle(Renderer &canvas, utils::Vector2f pos, utils::Vector2f size, Color color);