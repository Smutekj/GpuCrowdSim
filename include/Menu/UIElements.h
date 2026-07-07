#pragma once

#include "Text.h"
#include "Sprite.h"

#include "Layout.h"

struct Button
{
    std::string text;
    std::function<void()> on_click;
    Color background = {0, 0, 0, 1};
    Color outline = {0, 1, 1, 1};
};
void drawButton(const ui::UIElement &el, ui::DrawParams &params);

struct IconButton
{
    std::string text;
    Sprite icon;
    std::function<void()> on_click;
    Color background = {0, 0, 0, 1};
    Color outline = {0, 1, 1, 1};
};
void drawIconButton(const ui::UIElement &el, ui::DrawParams &params);

struct HoverableSpriteContent
{
    Sprite icon;
    Sprite hovered_icon;
};
void drawSpriteHoverable(const ui::UIElement &el, ui::DrawParams &params);
void drawSprite(const ui::UIElement &el, ui::DrawParams &params);

struct SliderContent
{
    float value;
    float min = 0;
    float max = 100;
    Text text;
    std::string id;
    std::function<void(float)> on_change = [](float) {};
    int fixed_ticks_count = -1;

    float getValue(const utils::Vector2f &mouse_pos, const ui::UIElement &el) const
    {
        utils::Vector2f pos_in_slider = mouse_pos - (el.pos + el.padding.x);
        float value = pos_in_slider.x / el.getContentSize().x;
        value = std::clamp(value, 0.f, 1.f);
        if (fixed_ticks_count > 0)
        {
            value = std::floor(value * fixed_ticks_count + 0.5f / fixed_ticks_count) / (float)fixed_ticks_count;
        }
        value = std::lerp(min, max, value);
        return value;
    }
};

struct CheckBoxContent
{
    bool *value = nullptr;
    ui::AnimationId anim_id;
    ui::UIElementId el_id;
    ui::UI *p_ui;
    float anim_start = 0.f;
    float anim_x = 0.f;
    Text text;
    std::string id;
    std::function<void(bool)> on_change;
};

struct TextContent
{
    Text text;
    float scale = 1.f;
    ui::AnchorPosition position = ui::AnchorPosition::Center;
};
void drawText(const ui::UIElement &el, ui::DrawParams &params);

void drawBottomSeparatorSmall(const ui::UIElement &el, ui::DrawParams &params);
void drawBottomSeparator(const ui::UIElement &el, ui::DrawParams &params);

void drawMultiLineText(const ui::UIElement &el, ui::DrawParams &params);
float getMultiLineTextHeight(const ui::UIElement &el);
float getMultiLineTextHeight2(const ui::UIElement &el);
