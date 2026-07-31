#include "UIElements.h"

#include "DrawLayer.h"
#include "Text.h"
#include "BlurredRect.h"

#include "Assets.h"

void drawButton(const ui::UIElement &el, ui::DrawParams &params)
{
    float scale_mult = el.mouse_hovered ? 1.1 : 1.0;
    auto &content = *(Button *)(el.content);

    Text text(params.assets.fonts.at("MoonhouseSmall").get());
    text.setText(content.text);
    text.setScale(Vec2{scale_mult, scale_mult});
    text.centerAround(el.getCenter());
    text.m_depth = (float)params.depth;
    Rectf bb = text.getBoundingBox();
    params.layers.getCanvas("Window").drawText2(text);
    text.setScale(1.f, 1.f);
    BlurredRect rect;
    rect.pos = el.getCenter();
    rect.scale = el.size / 2.f;
    rect.scale *= scale_mult;
    rect.fill_color = content.background;
    rect.outline_color = content.outline;
    rect.corner_radius = 0.3;
    rect.outline_width = rect.scale.y * 0.2;
    rect.depth = (float)params.depth - 0.5f;
    if (el.mouse_hovered)
    {
        rect.fill_color = {0.5, 0.5, 0.5, 1.};
    }
    params.layers.getCanvas("Window").drawBatched(rect, "skewedRoundedRect");
};

void drawIconButton(const ui::UIElement &el, ui::DrawParams &params)
{
    float scale_mult = el.mouse_hovered ? 1.1 : 1.0;
    auto &content = *(IconButton *)(el.content);

    Text text(params.assets.fonts.at("MoonhouseSmall").get(), content.text);
    text.setScale(Vec2{scale_mult, scale_mult});
    Rectf bb = text.getBoundingBox();
    // text.setPosition(el.pos.x + el.padding.x + 10, 0.f);
    // text.centerAroundY(el.getCenter().y);
    text.centerAround(el.getCenter());
    text.m_depth = (float)params.depth;
    params.layers.getCanvas("Window").drawText2(text);
    text.setScale(1.f, 1.f);

    float icon_size = el.getContentHeight() * 0.4;
    float icon_aspect = content.icon.getAspect();
    content.icon.depth = (float)params.depth;
    content.icon.setScale(icon_size / icon_aspect / 2.f, icon_size / 2.f);
    content.icon.setPosition(el.pos.x + el.padding.x + 1.5f * icon_size, el.getCenter().y);
    params.layers.getCanvas("Window").drawSprite(content.icon);
    content.icon.setPosition(el.pos.x + el.getContentWidth() - 1.5f * icon_size, el.getCenter().y);
    params.layers.getCanvas("Window").drawSprite(content.icon);

    BlurredRect rect;
    rect.pos = el.getCenter();
    rect.scale = el.size / 2.f;
    rect.scale *= scale_mult;
    rect.fill_color = content.background;
    rect.outline_color = content.outline;
    rect.corner_radius = 0.3;
    rect.outline_width = rect.scale.y * 0.2;
    rect.depth = (float)params.depth - 0.5f;
    if (el.mouse_hovered)
    {
        rect.fill_color = {0.5, 0.5, 0.5, 1.};
    }
    params.layers.getCanvas("Window").drawBatched(rect, "skewedRoundedRect");
};

void drawSprite(const ui::UIElement &el, ui::DrawParams &params)
{
    auto &content = *(Sprite *)(el.content);

    float aspect = content.getAspect();
    content.setPosition(el.getCenter());
    float x_aspect = std::max(aspect, 1.f);
    float y_aspect = std::min(aspect, 1.f);
    content.setScale(el.getContentSize().x / 2.f / x_aspect, el.getContentSize().x / 2.f * y_aspect);
    content.setRotation(utils::radians(el.angle));
    content.depth = (float)params.depth;
    params.layers.getCanvas("Window").drawSprite(content);
};

void drawSpriteHoverable(const ui::UIElement &el, ui::DrawParams &params)
{
    auto &content = *(HoverableSpriteContent *)(el.content);

    if (!el.mouse_hovered)
    {
        float aspect = content.icon.getAspect();
        content.icon.setPosition(el.getCenter());
        content.icon.setScale(el.getContentSize().x / 2.f, el.getContentSize().x / 2.f * aspect);
        content.icon.setRotation(utils::radians(el.angle));
        content.icon.depth = (float)params.depth;
        params.layers.getCanvas("Window").drawSprite(content.icon);
    }
    else
    {
        float aspect = content.hovered_icon.getAspect();
        content.hovered_icon.setPosition(el.getCenter());
        content.hovered_icon.setScale(el.getContentSize().x / 2.f, el.getContentSize().x / 2.f * aspect);
        content.hovered_icon.setRotation(utils::radians(el.angle));
        content.hovered_icon.depth = (float)params.depth;
        params.layers.getCanvas("Window").drawSprite(content.hovered_icon);
    }
};

void drawText(const ui::UIElement &el, ui::DrawParams &params)
{
    auto &content = *(TextContent *)(el.content);

    Rectf bb = content.text.getBoundingBox();
    content.text.m_depth = (float)(params.depth);
    if (content.position == ui::AnchorPosition::Center)
    {
        content.text.centerAround(el.getCenter());
    }
    else if (content.position == ui::AnchorPosition::CenterRight)
    {
        content.text.setPosition(el.pos.x + el.size.x - bb.width - el.padding.x, 0);
        content.text.centerAroundY(el.getCenter().y);
    }
    else if (content.position == ui::AnchorPosition::CenterLeft)
    {
        content.text.setPosition(el.pos.x + el.padding.x, 0);
        content.text.centerAroundY(el.getCenter().y);
    }
    else if (content.position == ui::AnchorPosition::BottomRight)
    {
        content.text.setPosition(el.pos.x + el.size.x - bb.width - el.padding.x, el.pos.y + el.padding.y);
    }
    else
    {
        content.text.setPosition(el.pos + el.padding);
    }

    content.text.m_depth = (float)params.depth;
    content.text.m_color.a = 255;
    content.text.m_glow_color.a = 0;
    params.layers.getCanvas("Window").drawText2(content.text);
    content.text.m_depth = (float)params.depth - 0.1f;
    content.text.m_color.a = 0;
    content.text.m_glow_color.a = 255;
    params.layers.getCanvas("Window").drawText2(content.text);
}

void drawBottomSeparatorSmall(const ui::UIElement &el, ui::DrawParams &params)
{
    RectangleSimple r;
    Vec2 line_pos = {el.pos.x + el.size.x / 2.f, el.pos.y};
    r.setPosition(line_pos);
    r.setScale(el.size.x, 2.f);
    r.m_color = {1, 1, 1, 1};
    r.depth = (float)(params.depth);
    params.layers.getCanvas("Window").drawRectangle(r, "smoothLine");
}
void drawBottomSeparator(const ui::UIElement &el, ui::DrawParams &params)
{
    RectangleSimple r;
    Vec2 line_pos = {el.pos.x + el.size.x / 2.f, el.pos.y};
    r.setPosition(line_pos);
    r.setScale(el.size.x, 10.f);
    r.m_color = {1, 1, 1, 1};
    r.depth = (float)(params.depth);
    params.layers.getCanvas("Window").drawRectangle(r, "smoothLine");
}

void drawMultiLineText(const ui::UIElement &el, ui::DrawParams &params)
{
    auto &content = *(MultiLineText *)(el.content);
    content.setPageWidth(el.getContentWidth());
    content.setPosition(el.pos - el.padding + Vec2{0, el.size.y});
    content.m_depth = (float)params.depth;
    content.drawInto2(params.layers.getCanvas("Window"));
}
float getMultiLineTextHeight(const ui::UIElement &el)
{
    auto &content = *(MultiLineText *)(el.content);
    content.setPageWidth(el.getContentWidth());
    return content.calculatePageHeight();
}