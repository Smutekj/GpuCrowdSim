#include "UIButtons.h"

#include "DrawLayer.h"
#include "Animation.h"

UIButtonI::UIButtonI()
{
}

bool UIButtonI::isPushed() const
{
    return m_is_pushed;
}

int UIButtonI::getFingerId() const
{
    return m_finger_id;
}

void UIButtonI::setOnClick(std::function<void(const utils::Vector2f &)> on_click)
{
    m_on_click = on_click;
}

void UIButtonI::setOnRelease(std::function<void(const utils::Vector2f &)> on_release)
{
    m_on_release = on_release;
}
void UIButtonI::setOnMotion(std::function<void(const utils::Vector2f &, const utils::Vector2f &)> on_motion)
{
    m_on_motion = on_motion;
}

Rectf UIButtonI::getBoundingBox() const
{
    return {getPosition().x - std::abs(getScale().x),
            getPosition().y - std::abs(getScale().y),
            std::abs(getScale().x * 2), std::abs(getScale().y * 2)};
}

void UIButtonI::handleEvent(const SDL_Event &event, utils::Vector2f cursor_pos)
{
    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT)
    {
    }
    if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT)
    {
    }
    if (event.type == SDL_MOUSEMOTION)
    {
        // handleMotionEvent(cursor_pos, , 0);
    }
}

void UIButtonI::handleMotionEvent(utils::Vector2f init_pos, utils::Vector2f final_pos, int finger_id)
{
    auto bb = getBoundingBox();
    if (m_is_pushed && !bb.contains(final_pos) && finger_id == m_finger_id)
    {
        m_on_release(final_pos);
        m_is_pushed = false;
        m_finger_id = -1;
    }
    if (bb.contains(init_pos) && bb.contains(final_pos) && finger_id == m_finger_id)
    {
        m_on_motion(init_pos, final_pos);
    }
}

void UIButtonI::handleReleaseEvent(utils::Vector2f touch_pos)
{
    if (getBoundingBox().contains(touch_pos))
    {
        m_on_release(touch_pos);
    }
    m_finger_id = -1;
    m_is_pushed = false;
}

bool UIButtonI::handlePushEvent(utils::Vector2f touch_pos, int finger_id)
{
    if (getBoundingBox().contains(touch_pos))
    {
        m_finger_id = finger_id;
        if (!m_is_pushed)
        {
            m_on_click(touch_pos);
            m_is_pushed = true;
        }
        return true;
    }
    return false;
}

void UIButtonI::draw(Renderer &canvas, Assets &assets)
{
    if (m_draw)
    {
        m_draw(*this, canvas, assets);
    }
    else
    {
        drawImpl(canvas, assets);
    }
}

// IconButton2::IconButton2(Texture &texture)
//     : m_icon(texture)
// {
// }
// IconButton2::IconButton2(const Sprite &icon)
//     : m_icon(icon)
// {
// }

// void IconButton2::setIcon(const Sprite &icon)
// {
//     m_icon = icon;
// }

// void IconButton2::drawImpl(Renderer &canvas, Assets &assets)
// {
//     m_icon.setPosition(getPosition());
//     m_icon.setScale(getScale());
//     m_icon.setRotation(getRotation());
//     if (m_is_pushed)
//     {
//         m_when_pushed(m_icon);
//     }
//     canvas.drawSprite(m_icon);
// }

// void IconButton2::setWhenPushed(std::function<void(Sprite &)> pushed)
// {
//     m_when_pushed = pushed;
// }

// void drawShinyRectangle(Renderer &canvas, utils::Vector2f pos, utils::Vector2f size, Color color)
// {

//     float line_w = 2.0f;
//     utils::Vector2f l_size = {size.x, size.y};
//     // RectangleSimple line_rect;
//     // line_rect.setColor(color);
//     // line_rect.setScale(line_w * 2, size.y + line_w);
//     // line_rect.setPosition(Vec2{pos.x - size.x / 2.f - line_w, pos.y});
//     // canvas.drawRectangle(line_rect, color, "gradientX");
//     // line_rect.setRotation(180.f);
//     // line_rect.setPosition(Vec2{pos.x + size.x / 2.f + line_w, pos.y});
//     // canvas.drawRectangle(line_rect, color, "gradientX");
//     // line_rect.setRotation(0.f);
//     // line_rect.setScale(size.x + line_w, line_w * 2);
//     // line_rect.setPosition(Vec2{pos.x, pos.y - size.y / 2.f - line_w});
//     // canvas.drawRectangle(line_rect, color, "gradientY");
//     // line_rect.setRotation(180.f);
//     // line_rect.setPosition(Vec2{pos.x, pos.y + size.y / 2.f + line_w});
//     // canvas.drawRectangle(line_rect, color, "gradientY");
//     canvas.drawLineBatched({pos.x + size.x / 2.f, pos.y + l_size.y / 2.f + line_w / 2.f},
//                            {pos.x + l_size.x / 2.f, pos.y - l_size.y / 2.f - line_w / 2.f}, line_w,
//                            color);
//     canvas.drawLineBatched({pos.x + l_size.x / 2.f + line_w / 2.f, pos.y - l_size.y / 2.f},
//                            {pos.x - l_size.x / 2.f - line_w / 2.f, pos.y - l_size.y / 2.f}, line_w,
//                            color);
//     canvas.drawLineBatched({pos.x - l_size.x / 2.f, pos.y - l_size.y / 2.f - line_w / 2.f},
//                            {pos.x - l_size.x / 2.f, pos.y + l_size.y / 2.f + line_w / 2.f}, line_w,
//                            color);
//     canvas.drawLineBatched({pos.x - l_size.x / 2.f - line_w / 2.f, pos.y + l_size.y / 2.f},
//                            {pos.x + l_size.x / 2.f + line_w / 2.f, pos.y + l_size.y / 2.f}, line_w,
//                            color);
// }
