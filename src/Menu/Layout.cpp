#include "Layout.h"

#include <Renderer.h>
#include <RenderTarget.h>
#include <DrawLayer.h>
#include <Logging.h>
#include <ViewMatrix.h>

#include "Assets.h"
#

namespace ui
{
    static constexpr double CLICK_DEBOUNCE_TIME = 0.2;

    static void drawBoundingBox(Renderer &canvas, const UIElement &element);

    UI::UI(RenderTarget &window)
        : m_window(&window)
    {
        m_root = getFromFreelist();
        get(m_root).parent = m_root;
        get(m_root).size = Vec2{window.getSize()};
    }

    UIElement &UI::get(UIElementId id)
    {
        return elements.at(id);
    }

    void UI::updateEvents(UIElementId element_id, float dt)
    {
        UIElement &el = elements.at(element_id);
        EventListenerId current_id = el.listener_head_id;
        while (current_id != NULL_ELEMENT)
        {
            EventListener &listener = listeners.at(current_id);
            listener.last_click_time += dt;
            current_id = listener.next;
        }
    }

    void UI::updateAnimations(UIElementId element_id, float dt)
    {
        UIElement &el = elements.at(element_id);
        std::vector<AnimationId> to_remove;

        AnimationId current_anim_id = el.animation_head_id;
        while (current_anim_id != NULL_ELEMENT)
        {
            AnimationComponent &animation = animations.at(current_anim_id);
            bool should_be_removed = !animation.animate(el, dt);
            if (should_be_removed)
            {
                to_remove.push_back(current_anim_id);
            }
            current_anim_id = animation.next;

            el.pos += animation.offset;
            el.size += animation.size_offset;
        }

        while (!to_remove.empty())
        {
            removeAnimation(to_remove.back(), el.animation_head_id);
            to_remove.pop_back();
        }
    }

    void UI::updateAnimations(float dt)
    {
        auto animate = [this, dt](UIElementId id)
        {
            UIElement &el = elements.at(id);
            std::vector<AnimationId> to_remove;

            AnimationId current_anim_id = el.animation_head_id;
            while (current_anim_id != NULL_ELEMENT)
            {
                AnimationComponent &animation = animations.at(current_anim_id);
                bool should_be_removed = !animation.animate(el, dt);
                if (should_be_removed)
                {
                    to_remove.push_back(current_anim_id);
                }
                current_anim_id = animation.next;

                el.pos += animation.offset;
                el.size += animation.size_offset;
            }

            while (!to_remove.empty())
            {
                removeAnimation(to_remove.back(), el.animation_head_id);
                to_remove.pop_back();
            }
        };
        forEach(m_root, animate);
    }

    bool UI::handleEvent(const SDL_Event &event)
    {
        bool handled = false;
        if (event.type == SDL_MOUSEBUTTONDOWN || event.type == SDL_MOUSEBUTTONUP)
        {
            handled |= handleMouseButtonEvent(event.button);
        }
        else if (event.type == SDL_MOUSEMOTION)
        {
            handled |= handleMouseMotionEvent(event.motion);
        }
        else if (event.type == SDL_MOUSEWHEEL)
        {
            handled |= handleWheelEvent(event.wheel);
        }
        else if (event.type == SDL_TEXTINPUT)
        {
           handled |= handleTextInputEvent(event.text);
        }
        else if (event.type == SDL_KEYDOWN || event.type == SDL_KEYUP)
        {
            handled |= handleKeyboardEvent(event.key);
        }
        return handled;
    }
    bool UI::handleMouseButtonEvent(const SDL_MouseButtonEvent &event)
    {
        utils::Vector2f mouse_position = {event.x, m_window->getSize().y - event.y};

        //! get rid of focus if clicking away
        if (m_focused_element_id != NULL_ELEMENT &&
            event.type == SDL_EventType::SDL_MOUSEBUTTONDOWN &&
            elements.at(m_focused_element_id).contains(mouse_position))
        {
            elements.at(m_focused_element_id).focused = false;
        }

        if (event.type == SDL_MOUSEBUTTONUP)
        {
            forEach(m_root, [](UIElement &el)
                    { el.mouse_held = false; });
        }

        m_event_stack.push_back({m_root, EventListenerResult::Pass});

        bool focus_given = false;

        while (!m_event_stack.empty())
        {
            auto [current_id, result, going_down] = m_event_stack.back();
            UIElement &current = elements.at(current_id);
            m_event_stack.back().going_down = false;

            //! do not walk down
            if (!current.contains(mouse_position))
            {
                m_event_stack.pop_back();
                continue;
            }

            if (going_down)
            {
                UIElementId child_id = current.first_child;
                while (child_id != NULL_ELEMENT)
                {
                    m_event_stack.push_back({child_id});
                    child_id = elements.at(child_id).sibling;
                }

                continue;
            }

            m_event_stack.pop_back();

            EventListenerId listener_id = current.listener_head_id;
            while (listener_id != NULL_ELEMENT)
            {
                EventListener &listener = listeners.at(listener_id);
                if (event.type == SDL_MOUSEBUTTONDOWN)
                {
                    bool is_click = std::holds_alternative<MouseClickCallback>(listener.callback);
                    bool is_down = std::holds_alternative<MouseButtonDownCallback>(listener.callback);
                    if (is_click && !current.mouse_held && listener.last_click_time > CLICK_DEBOUNCE_TIME)
                    {
                        listener.last_click_time = 0.;
                        result = std::get<MouseClickCallback>(listener.callback).fn(event, current, mouse_position, listener.data);
                    }
                    else if (is_down)
                    {
                        result = std::get<MouseButtonDownCallback>(listener.callback).fn(event, current, mouse_position, listener.data);
                    }
                }
                else if (event.type == SDL_MOUSEBUTTONUP &&
                         std::holds_alternative<MouseButtonUpCallback>(listener.callback))
                {
                    result = std::get<MouseButtonUpCallback>(listener.callback).fn(event, current, mouse_position, listener.data);
                }

                listener_id = listener.next;
            }

            if (!focus_given &&
                event.type == SDL_EventType::SDL_MOUSEBUTTONDOWN)
            {
                if (m_focused_element_id != NULL_ELEMENT)
                {
                    elements.at(m_focused_element_id).focused = false;
                }
                m_focused_element_id = current_id;
                current.focused = true;
                current.mouse_held = true;
                focus_given = true;
            }

            if (result == EventListenerResult::ConsumeEvent)
            {
                return true;
            }
        }
        
        return false;
    }

    bool UI::handleWheelEvent(const SDL_MouseWheelEvent &event)
    {
        utils::Vector2f mouse_position = {event.mouseX, m_window->getSize().y - event.mouseY};

        m_event_stack.push_back({m_root, EventListenerResult::Pass});

        while (!m_event_stack.empty())
        {
            auto [current_id, result, going_down] = m_event_stack.back();
            UIElement &current = elements.at(current_id);
            m_event_stack.back().going_down = false;

            //! do not walk down
            if (!current.contains(mouse_position))
            {
                m_event_stack.pop_back();
                continue;
            }

            if (going_down)
            {
                UIElementId child_id = current.first_child;
                while (child_id != NULL_ELEMENT)
                {
                    m_event_stack.push_back({child_id});
                    child_id = elements.at(child_id).sibling;
                }

                continue;
            }

            m_event_stack.pop_back();

            EventListenerId listener_id = current.listener_head_id;
            while (listener_id != NULL_ELEMENT)
            {
                EventListener &listener = listeners.at(listener_id);
                bool is_wheel = std::holds_alternative<MouseWheelCallback>(listener.callback);
                if (is_wheel)
                {
                    //! only one element get's wheel event, so we stop propagating
                    std::get<MouseWheelCallback>(listener.callback).fn(event, current, mouse_position, listener.data);
                    return true;
                }
                listener_id = listener.next;
            }
        }
        return false;
    }

    bool UI::handleKeyboardEvent(const SDL_KeyboardEvent &event)
    {
        bool handled = false;
        //! focused always gets event
        if (m_focused_element_id != NULL_ELEMENT)
        {
            EventListenerId listener_id = elements.at(m_focused_element_id).listener_head_id;
            while (listener_id != NULL_ELEMENT)
            {
                EventListener &listener = listeners.at(listener_id);
                if (std::holds_alternative<KeyDownCallback>(listener.callback) &&
                    event.type == SDL_KEYDOWN)
                {
                    std::get<KeyDownCallback>(listener.callback).fn(event, elements.at(m_focused_element_id), listener.data);
                    handled  |= true;
                }
                if (std::holds_alternative<KeyUpCallback>(listener.callback) &&
                    event.type == SDL_KEYUP)
                {
                    std::get<KeyUpCallback>(listener.callback).fn(event, elements.at(m_focused_element_id), listener.data);
                    handled  |= true;
                }
                listener_id = listener.next;
            }
        }
        return handled;
    }

    bool UI::handleTextInputEvent(const SDL_TextInputEvent &event)
    {
        //! focused always gets event
        if (m_focused_element_id != NULL_ELEMENT)
        {
            EventListenerId listener_id = elements.at(m_focused_element_id).listener_head_id;
            while (listener_id != NULL_ELEMENT)
            {
                EventListener &listener = listeners.at(listener_id);
                if (std::holds_alternative<TextInputCallback>(listener.callback))
                {
                    std::get<TextInputCallback>(listener.callback).fn(event, elements.at(m_focused_element_id), listener.data);
                    return true;
                }
                listener_id = listener.next;
            }
        }
        return false;
    }

    bool UI::handleMouseMotionEvent(const SDL_MouseMotionEvent &event)
    {
        utils::Vector2f mouse_position = {event.x, m_window->getSize().y - event.y};

        //! focused always gets event
        if (m_focused_element_id != NULL_ELEMENT)
        {
            EventListenerId listener_id = elements.at(m_focused_element_id).listener_head_id;
            while (listener_id != NULL_ELEMENT)
            {
                EventListener &listener = listeners.at(listener_id);
                if (std::holds_alternative<MouseMotionCallback>(listener.callback))
                {
                    std::get<MouseMotionCallback>(listener.callback).fn(event, elements.at(m_focused_element_id), mouse_position, listener.data);
                }
                listener_id = listener.next;
            }
        }

        m_event_stack.push_back({.current_id = m_root});

        while (!m_event_stack.empty())
        {
            UIElementId current_id = m_event_stack.back().current_id;
            UIElement &current = elements.at(current_id);
            m_event_stack.pop_back();

            UIElementId child_id = current.first_child;
            while (child_id != NULL_ELEMENT)
            {
                m_event_stack.push_back({.current_id = child_id});
                child_id = elements.at(child_id).sibling;
            }

            bool contains_mouse = current.contains(mouse_position);
            if (!contains_mouse)
            {
                if (current.mouse_hovered)
                {
                    current.mouse_hovered = false;
                    //! mouse just left
                    EventListenerId listener_id = current.listener_head_id;
                    while (listener_id != NULL_ELEMENT)
                    {
                        EventListener &listener = listeners.at(listener_id);
                        if (std::holds_alternative<MouseLeftCallback>(listener.callback))
                        {
                            std::get<MouseLeftCallback>(listener.callback).fn(current, mouse_position, listener.data);
                        }
                        listener_id = listener.next;
                    }
                }
                continue;
            }

            EventListenerId listener_id = current.listener_head_id;
            while (listener_id != NULL_ELEMENT)
            {
                EventListener &listener = listeners.at(listener_id);
                if (std::holds_alternative<MouseMotionCallback>(listener.callback))
                {
                    std::get<MouseMotionCallback>(listener.callback).fn(event, current, mouse_position, listener.data);
                }
                if (std::holds_alternative<MouseEnteredCallback>(listener.callback) &&
                    !current.mouse_hovered)
                {
                    std::get<MouseEnteredCallback>(listener.callback).fn(current, mouse_position, listener.data);
                }
                listener_id = listener.next;
            }
            current.mouse_hovered = true;
        }
        return false;
    }

    void UI::draw(DrawParams &params)
    {
        m_to_visit.push_back(m_root);
        while (!m_to_visit.empty())
        {
            UIElementId current_id = m_to_visit.front();
            m_to_visit.pop_front();

            const UIElement &element = elements.at(current_id);
            element.draw(element, params);

            if (element.first_child == NULL_ELEMENT)
            {
                continue;
            }

            UIElementId child_id = element.first_child;
            while (child_id != NULL_ELEMENT)
            {
                m_to_visit.push_back(child_id);
                child_id = elements.at(child_id).sibling;
            }
        }
    }

    void UI::drawRecursion(Renderer &window, DrawParams &params, UIElementId id, int depth)
    {
        const UIElement &element = elements.at(id);
        if (!element.visible)
        {
            return;
        }
        if (element.scrollable)
        {
            //! flush everything in pipeline to prevent scrollable from cutting it off
            window.drawAll();
        }

        if (element.draw && window.m_view.intersects(element.getBoundingBox()))
        {
            params.depth = depth;
            element.draw(element, params);
        }

        UIElementId child_id = element.first_child;
        while (child_id != NULL_ELEMENT)
        {
            drawRecursion(window, params, child_id, depth + 1);

            child_id = elements.at(child_id).sibling;
        }

        if (element.scrollable)
        {
            glEnable(GL_SCISSOR_TEST);
            glScissor(element.pos.x,
                      element.pos.y,
                      element.size.x,
                      element.size.y);
            params.layers.drawInto(window, getMatrix(window.m_view));
            glDisable(GL_SCISSOR_TEST);
        }
    }
    void UI::drawRecursion(Renderer &window, DrawParams params)
    {
        params.depth = 0;
        drawRecursion(window, params, m_root, 0);
    }

    void UI::drawBoundingBoxes(Renderer &canvas)
    {
        auto draw_bounding_box = [&](UIElementId id)
        {
            drawBoundingBox(canvas, elements.at(id));
        };
        forEach(m_root, draw_bounding_box);
    }
    void UI::determineSize()
    {
        //! root is always window size;
        UIElementId child_id = elements.at(m_root).first_child;
        while (child_id != NULL_ELEMENT)
        {
            determineSize(child_id);
            child_id = elements.at(child_id).sibling;
        }
    }
    void UI::determineSize(UIElementId element_id)
    {
        UIElement &element = elements.at(element_id);
        UIElement &parent = elements.at(element.parent);

        UIElementId child_id = element.first_child;
        while (child_id != NULL_ELEMENT)
        {
            determineSize(child_id);
            child_id = elements.at(child_id).sibling;
        }

        float aspect = element.size.y / element.size.x;

        auto sizex_visitor = [&](auto &&size_strategy) -> float
        {
            using T = std::decay_t<decltype(size_strategy)>;
            if constexpr (std::is_same_v<T, AbsoluteLength>)
            {
                return size_strategy;
            }
            else if constexpr (std::is_same_v<T, ParentWidthRatio>)
            {
                return size_strategy.ratio * parent.getContentSize().x;
            }
            else if constexpr (std::is_same_v<T, ParentHeightRatio>)
            {
                return size_strategy.ratio * parent.getContentSize().y;
            }
            else if constexpr (std::is_same_v<T, WindowWidthRatio>)
            {
                return size_strategy.ratio * m_window->getSize().x;
            }
            else if constexpr (std::is_same_v<T, WindowHeightRatio>)
            {
                return size_strategy.ratio * m_window->getSize().y;
            }
            else if constexpr (std::is_same_v<T, Calculated>)
            {
                return size_strategy.content_size(element);
            }
            return element.size.x;
        };
        element.size.x = std::visit(sizex_visitor, element.size_strategy_x);

        auto sizey_visitor = [&](auto &&size_strategy) -> float
        {
            using T = std::decay_t<decltype(size_strategy)>;
            if constexpr (std::is_same_v<T, AbsoluteLength>)
            {
                return size_strategy;
            }
            else if constexpr (std::is_same_v<T, ParentWidthRatio>)
            {
                return size_strategy.ratio * parent.getContentSize().x;
            }
            else if constexpr (std::is_same_v<T, ParentHeightRatio>)
            {
                return size_strategy.ratio * parent.getContentSize().y;
            }
            else if constexpr (std::is_same_v<T, WindowWidthRatio>)
            {
                return size_strategy.ratio * m_window->getSize().x;
            }
            else if constexpr (std::is_same_v<T, WindowHeightRatio>)
            {
                return size_strategy.ratio * m_window->getSize().y;
            }
            else if constexpr (std::is_same_v<T, Calculated>)
            {
                return size_strategy.content_size(element);
            }
            return element.size.y;
        };
        element.size.y = std::visit(sizey_visitor, element.size_strategy_y);

        if (std::holds_alternative<WrapContent>(element.size_strategy_x))
        {
            element.size.x = resizeWrapContentX(element_id);
        }
        else if (std::holds_alternative<KeepAspect>(element.size_strategy_x))
        {
            element.size.x = element.size.y / aspect;
        }
        else if (std::holds_alternative<ForceAspect>(element.size_strategy_x))
        {
            element.size.x = element.size.y / std::get<ForceAspect>(element.size_strategy_x).aspect;
        }

        if (std::holds_alternative<WrapContent>(element.size_strategy_y))
        {
            element.size.y = resizeWrapContentY(element_id);
        }
        else if (std::holds_alternative<KeepAspect>(element.size_strategy_y))
        {
            element.size.y = element.size.x * aspect;
        }
        else if (std::holds_alternative<ForceAspect>(element.size_strategy_y))
        {
            element.size.y = element.size.x * std::get<ForceAspect>(element.size_strategy_y).aspect;
        }
    }

    void UI::applyLayout(float dt)
    {
        determineSize();

        //! update debounce times

        m_to_visit.push_back(m_root);
        while (!m_to_visit.empty())
        {
            UIElementId current_id = m_to_visit.front();
            m_to_visit.pop_front();

            UIElement &element = elements.at(current_id);

            //! position myself if not part of the layout based on my strategy
            auto position_visitor = [&](auto &&position_strategy)
            {
                using T = std::decay_t<decltype(position_strategy)>;
                if constexpr (std::is_same_v<T, ParentOffset>)
                {
                    element.layout_pos = elements.at(element.parent).layout_pos +
                                         Vec2{
                                             dimensionValue(position_strategy.offset_x, current_id),
                                             dimensionValue(position_strategy.offset_y, current_id)};
                }
                else if constexpr (std::is_same_v<T, AbsoluteOffset>)
                {
                    element.layout_pos = Vec2{
                        dimensionValue(position_strategy.offset_x, current_id),
                        dimensionValue(position_strategy.offset_y, current_id)};
                }
                else if constexpr (std::is_same_v<T, ParentAnchor>)
                {
                    element.layout_pos = anchorPosition(element, elements.at(element.parent), position_strategy);
                }
                else if constexpr (std::is_same_v<T, None>)
                {
                }
            };
            std::visit(position_visitor, element.position);

            //! apply offset to layout
            element.pos = element.layout_pos;
            updateAnimations(current_id, dt);
            updateEvents(current_id, dt);
            element.pos += Vec2{
                dimensionValue(element.pos_offset_x, current_id),
                dimensionValue(element.pos_offset_y, current_id),
            };

            //! position all children that participate in layout tree
            applyLayoutSingle(current_id, element.layout);

            if (element.first_child == NULL_ELEMENT)
            {
                continue;
            }

            UIElementId child_id = element.first_child;
            while (child_id != NULL_ELEMENT)
            {
                m_to_visit.push_back(child_id);

                child_id = elements.at(child_id).sibling;
            }
        }
    }

    void UI::applyLayoutSingle(UIElementId element_id, LayoutStrategy &parent_layout)
    {
        UIElement &parent = elements.at(element_id);
        //! position absolute elements
        UIElementId child_id = parent.first_child;

        if (parent_layout.direction == LayoutDirection::Row)
        {
            arrangeChildrenInRow(element_id, parent_layout.arrangement);
            alignChildrenInRowCenter(element_id);
        }
        else if (parent_layout.direction == LayoutDirection::Column)
        {
            arrangeChildrenInColumn(element_id, parent_layout.arrangement);
            alignChildrenInColumnCenter(element_id);
        }
        else if (parent_layout.direction == LayoutDirection::Grid)
        {
            arrangeChildrenInGrid(element_id, parent_layout.arrangement);
        }
    }

    void UI::arrangeChildrenInRow(UIElementId element_id, Arrangement strategy)
    {
        switch (strategy)
        {
        case Arrangement::Front:
            arrangeChildrenInRowLeft(element_id);
            break;
        case Arrangement::Back:
            arrangeChildrenInRowRight(element_id);
            break;
        case Arrangement::Center:
            arrangeChildrenInRowCenter(element_id);
            break;
        case Arrangement::FillSpace:
            assert(false); //! not implemented yet
            break;
        default:
            break;
        }
    }
    void UI::arrangeChildrenInColumn(UIElementId element_id, Arrangement strategy)
    {
        switch (strategy)
        {
        case Arrangement::Front:
            arrangeChildrenInColumnTop(element_id);
            break;
        case Arrangement::Back:
            arrangeChildrenInColumnBottom(element_id);
            break;
        case Arrangement::Center:
            arrangeChildrenInColumnCenter(element_id);
            break;
        case Arrangement::FillSpace:
            assert(false); //! not implemented yet
            break;
        default:
            break;
        }
    }
    void UI::arrangeChildrenInGrid(UIElementId element_id, Arrangement strategy)
    {
        switch (strategy)
        {
        case Arrangement::Front:
            arrangeChildrenInGridCenter(element_id);
            break;
        case Arrangement::Back:
            break;
        case Arrangement::Center:
            arrangeChildrenInGridCenter(element_id);
            break;
        case Arrangement::FillSpace:
            assert(false); //! not implemented yet
            break;
        default:
            break;
        }
    }
    void UI::arrangeChildrenInGridCenter(UIElementId element_id)
    {
        UIElement &parent = elements.at(element_id);
        if (parent.first_child == NULL_ELEMENT)
        {
            return;
        }
        UIElement &first_child = elements.at(parent.first_child);

        //! all children will be positioned as if they had the same width equal to max width
        Vec2 margin = first_child.layout.margin;
        float max_child_width = maxChildrenWidth(element_id);
        float child_height = maxChildrenHeight(element_id);
        float row_height = child_height + 2 * margin.y;
        float free_width = parent.getContentSize().x;

        int children_in_row = (int)((free_width + 2 * margin.x) /
                                    (max_child_width + 2 * margin.x));
        children_in_row = std::max(children_in_row, 1);

        float row_width = children_in_row * (max_child_width + 2 * margin.x) -
                          2 * margin.x;
        float pos_x = parent.pos.x + parent.getContentSize().x / 2.f - row_width / 2.f;
        float pos_y = parent.pos.y + parent.size.y - parent.padding.y - child_height;

        float start_pos_x = pos_x;
        int col_count = 0;
        UIElementId child_id = parent.first_child;
        while (child_id != NULL_ELEMENT)
        {
            UIElement &child = elements.at(child_id);
            child_id = child.sibling;
            if (!std::holds_alternative<LayedOut>(child.position))
            {
                continue;
            }

            child.layout_pos = {pos_x, pos_y};
            pos_x += max_child_width + 2 * margin.x;
            col_count++;
            if (col_count >= children_in_row)
            {
                pos_x = start_pos_x;
                pos_y -= row_height;
                col_count = 0;
            }
        }
    }
    void UI::arrangeChildrenInGridTop(UIElementId element_id)
    {
    }

    bool UI::checkChildrenConsistency(UIElementId parent_id) const
    {
        assert(parent_id != NULL_ELEMENT);
        /*         const UIElement &parent = elements.at(parent_id);

                if (parent.first_child == NULL_ELEMENT || parent.last_child == NULL_ELEMENT)
                {
                    return parent.first_child == NULL_ELEMENT && parent.last_child == NULL_ELEMENT;
                }
                //! sibling of last child circles back to first child
                if (parent.last_child != NULL_ELEMENT && elements.at(parent.last_child).sibling != parent.first_child)
                {
                    return false;
                }

                //! remove from children list
                UIElementId current_id = elements.at(parent_id).first_child;
                UIElementId next_id = elements.at(current_id).sibling;
                do
                {
                    next_id = elements.at(current_id).sibling;
                    current_id = next_id;
                } while (next_id != parent.first_child);

                if (current_id != parent.last_child)
                {
                    return false;
                 }*/
        return true;
    }

    std::pair<UIElement &, UIElementId> UI::addElementToBack2(UIElementId parent_id)
    {
        UIElementId id = addElementToBack(parent_id);
        return {get(id), id};
    }
    std::pair<UIElement &, UIElementId> UI::addElementAsRightSibling2(UIElementId parent_id)
    {
        UIElementId id = addElementAsRightSibling(parent_id);
        return {get(id), id};
    }

    UIElementId UI::addElementToBack(UIElementId parent_id)
    {
        UIElement &parent = elements.at(parent_id);

        UIElementId new_id = getFromFreelist();

        elements.at(new_id).parent = parent_id;

        if (parent.first_child == NULL_ELEMENT)
        {
            //! first child being added
            parent.first_child = new_id;
            elements.at(new_id).prev_sibling = new_id;
            elements.at(new_id).sibling = NULL_ELEMENT;
            return new_id;
        }

        UIElementId last_child_id = elements.at(parent.first_child).prev_sibling;
        assert(elements.at(last_child_id).sibling == NULL_ELEMENT);

        elements.at(new_id).sibling = NULL_ELEMENT;
        elements.at(new_id).prev_sibling = last_child_id;

        elements.at(last_child_id).sibling = new_id;
        elements.at(parent.first_child).prev_sibling = new_id;

        return new_id;
    }

    UIElementId UI::addElementToFront(UIElementId parent_id)
    {
        UIElementId new_id = getFromFreelist();
        elements.at(new_id).parent = parent_id;

        UIElement &parent = elements.at(parent_id);

        elements.at(new_id).parent = parent_id;

        if (parent.first_child == NULL_ELEMENT)
        {
            elements.at(new_id).prev_sibling = new_id;
            elements.at(new_id).sibling = NULL_ELEMENT;
            parent.first_child = new_id;
            return new_id;
        }

        UIElementId old_first_child = parent.first_child;
        UIElementId last_child_id = elements.at(old_first_child).prev_sibling;

        elements.at(new_id).prev_sibling = last_child_id;
        elements.at(new_id).sibling = old_first_child;

        elements.at(old_first_child).prev_sibling = new_id;

        parent.first_child = new_id;

        return new_id;
    }

    UIElementId UI::addElementAsRightSibling(UIElementId left_sibling_id)
    {
        UIElementId new_id = getFromFreelist();

        UIElement &left_sibling = elements.at(left_sibling_id);

        UIElementId parent_id = left_sibling.parent;
        UIElement &parent = elements.at(parent_id);
        UIElementId last_child_id = elements.at(parent.first_child).prev_sibling;

        elements.at(new_id).sibling = left_sibling.sibling;
        elements.at(new_id).prev_sibling = left_sibling_id;
        elements.at(new_id).parent = parent_id;

        if (left_sibling.sibling != NULL_ELEMENT)
        {
            elements.at(left_sibling.sibling).prev_sibling = new_id;
        }
        else
        {
            assert(last_child_id == left_sibling_id);
            elements.at(parent.first_child).prev_sibling = new_id;
        }

        left_sibling.sibling = new_id;

        return new_id;
    }

    void UI::removeElement(UIElementId removed_id)
    {
        if (removed_id == NULL_ELEMENT)
        {
            return;
        }
        //! do not remove root or inactive elements!
        if (elements.at(removed_id).parent == NULL_ELEMENT)
        {
            return;
        }
        UIElement &removed = elements.at(removed_id);
        UIElementId parent_id = removed.parent;
        UIElement &parent = elements.at(parent_id);
        UIElementId last_child_id = elements.at(parent.first_child).prev_sibling;

        assert(parent_id != NULL_ELEMENT);

        //! remove from children list
        UIElementId current_id = elements.at(parent_id).first_child;

        if (removed.prev_sibling == removed_id)
        {
            // there is just one child element
            parent.first_child = NULL_ELEMENT;
        }
        else if (parent.first_child == removed_id)
        {
            //! removing first child of the parent
            assert(last_child_id == removed.prev_sibling);

            elements.at(removed.prev_sibling).sibling = removed.sibling;
            elements.at(removed.sibling).prev_sibling = removed.prev_sibling;

            parent.first_child = removed.sibling;
        }
        else if (removed.sibling == NULL_ELEMENT)
        {
            //! removing last child of the parent -> my sibling does not exist
            elements.at(removed.prev_sibling).sibling = removed.sibling;
            elements.at(parent.first_child).prev_sibling = removed.prev_sibling;
        }
        else
        {
            elements.at(removed.prev_sibling).sibling = removed.sibling;
            elements.at(removed.sibling).prev_sibling = removed.prev_sibling;
        }

        forEachChild(removed, [](UIElement &child)
                     { child.parent = NULL_ELEMENT; });

        //! return the removed element and all it's children to free list
        auto add_to_freelist = [this](UIElementId id)
        {
            elements.at(id).sibling = m_freelist_head;
            elements.at(id).parent = NULL_ELEMENT; //! deactivate the element
            m_freelist_head = id;

            //! clear components
            clearAnimations(id);
            clearListeners(id);
        };
        forEach(removed_id, add_to_freelist);
    }

    void UI::forEach(UIElementId root, std::function<void(UIElementId)> action)
    {
        m_to_visit.push_back(root);

        while (!m_to_visit.empty())
        {
            UIElementId current = m_to_visit.front();
            m_to_visit.pop_front();

            action(current);
            if (elements.at(current).first_child == NULL_ELEMENT)
            {
                continue;
            }

            UIElementId first_child_id = elements.at(current).first_child;
            UIElementId child_id = first_child_id;

            while (child_id != NULL_ELEMENT)
            {
                m_to_visit.push_back(child_id);
                child_id = elements.at(child_id).sibling;
            }
        }
    }
    void UI::forEach(UIElementId root, std::function<void(UIElement &)> action)
    {
        m_to_visit.push_back(root);

        while (!m_to_visit.empty())
        {
            UIElementId current = m_to_visit.front();
            m_to_visit.pop_front();

            action(get(current));
            if (elements.at(current).first_child == NULL_ELEMENT)
            {
                continue;
            }

            UIElementId first_child_id = elements.at(current).first_child;
            UIElementId child_id = first_child_id;

            while (child_id != NULL_ELEMENT)
            {
                m_to_visit.push_back(child_id);
                child_id = elements.at(child_id).sibling;
            }
        }
    }

    AnimationId UI::addAnimation(UIElementId element_id, AnimationComponent animation)
    {
        AnimationId head_id = elements.at(element_id).animation_head_id;

        AnimationId new_anim_id = animations.add(animation, head_id);
        elements.at(element_id).animation_head_id = new_anim_id;
        return new_anim_id;
    }
    void UI::removeAnimation(AnimationId id, AnimationId &anim_list_head)
    {
        if (!animations.contains(anim_list_head, id))
        {
            return;
        }
        animations.remove(id, anim_list_head);
    }
    void UI::clearAnimations(UIElementId id)
    {
        animations.clear(elements.at(id).animation_head_id);
    }

    EventListenerId UI::addListener(UIElementId element_id, EventListener listener)
    {
        EventListenerId head_id = elements.at(element_id).listener_head_id;
        EventListenerId new_listener_id = listeners.add(listener, head_id);
        elements.at(element_id).listener_head_id = new_listener_id;
        return new_listener_id;
    }
    void UI::removeListener(EventListenerId id, EventListenerId &listener_list_head)
    {
        listeners.remove(id, listener_list_head);
    }
    void UI::clearListeners(UIElementId id)
    {
        listeners.clear(elements.at(id).listener_head_id);
    }

    EventListenerId UI::addClickCallback(UIElementId element_id,
                                         std::function<void(utils::Vector2f)> callback)
    {
        ui::EventListener on_click;
        on_click.callback = ui::MouseClickCallback{
            [callback](const SDL_MouseButtonEvent &event, ui::UIElement &el, utils::Vector2f mouse_pos, void *data)
            {
                callback(mouse_pos);
                return ui::EventListenerResult::ConsumeEvent;
            }};
        return addListener(element_id, on_click);
    }
    
    EventListenerId UI::addClickCallback(UIElementId element_id,
                                         std::function<void(utils::Vector2f, ui::UIElement&)> callback)
    {
        ui::EventListener on_click;
        on_click.callback = ui::MouseClickCallback{
            [callback](const SDL_MouseButtonEvent &event, ui::UIElement &el, utils::Vector2f mouse_pos, void *data)
            {
                callback(mouse_pos, el);
                return ui::EventListenerResult::ConsumeEvent;
            }};
        return addListener(element_id, on_click);
    }

    float UI::totalChildrenWidth(UIElementId query_id) const
    {
        const UIElement &parent = elements.at(query_id);
        if (parent.first_child == NULL_ELEMENT)
        {
            return 0.f;
        }

        float width = 0.f;
        UIElementId child_id = parent.first_child;

        while (child_id != NULL_ELEMENT)
        {
            const UIElement &child = elements.at(child_id);
            child_id = child.sibling;
            if (!std::holds_alternative<LayedOut>(child.position))
            {
                continue;
            }
            width += child.size.x + 2 * child.layout.margin.x;
        }

        const UIElement &first_child = elements.at(parent.first_child);
        float first_child_margin = first_child.layout.margin.x;
        float last_child_margin = elements.at(first_child.prev_sibling).layout.margin.x;

        return width - first_child_margin - last_child_margin;
    }
    float UI::maxChildrenWidth(UIElementId query_id) const
    {
        float max_width = 0.f;
        forEachChild(elements.at(query_id), [&max_width](const UIElement &child)
                     { max_width = std::max(max_width, child.size.x); });

        return max_width;
    }

    float UI::totalChildrenHeight(UIElementId query_id) const
    {
        UIElementId child_id = elements.at(query_id).first_child;
        if (child_id == NULL_ELEMENT)
        {
            return 0.;
        }

        const UIElement &first_child = elements.at(child_id);
        const UIElement &last_child = elements.at(first_child.prev_sibling);

        float height = 0.f;
        while (child_id != NULL_ELEMENT)
        {
            const UIElement &child = elements.at(child_id);
            child_id = child.sibling;
            if (!std::holds_alternative<LayedOut>(child.position))
            {
                continue;
            }
            height += child.size.y + 2 * child.layout.margin.y;
        }

        return height -
               last_child.layout.margin.y -
               first_child.layout.margin.y;
    }

    float UI::maxChildrenHeight(UIElementId query_id) const
    {
        float max_height = 0.f;
        forEachChild(elements.at(query_id), [&max_height](const UIElement &child)
                     { max_height = std::max(max_height, child.size.y); });

        return max_height;
    }

    UIElementId UI::getId(const UIElement &el) const
    {
        UIElementId id = (&el - &elements.at(0));
        if (id >= elements.max_size())
        {
            return NULL_ELEMENT;
        }
        return id;
    }

    void UI::forEachChild(const UIElement &parent, const std::function<void(const UIElement &)> &action) const
    {
        UIElementId child_id = parent.first_child;
        while (child_id != NULL_ELEMENT)
        {
            action(elements.at(child_id));
            child_id = elements.at(child_id).sibling;
        }
    }

    void UI::forEachChild(UIElement &parent, const std::function<void(UIElement &)> &action)
    {
        UIElementId child_id = parent.first_child;
        while (child_id != NULL_ELEMENT)
        {
            action(elements.at(child_id));
            child_id = elements.at(child_id).sibling;
        }
    }

    void UI::forEachChild(UIElement &parent, void (*action)(UIElement &, void *), void *data)
    {
        UIElementId child_id = parent.first_child;
        while (child_id != NULL_ELEMENT)
        {
            action(elements.at(child_id), data);
            child_id = elements.at(child_id).sibling;
        }
    }

    void UI::alignChildrenInRowCenter(UIElementId element_id)
    {
        UIElement &parent = elements.at(element_id);

        float parent_center = parent.pos.y + parent.size.y / 2.f;
        auto position_from_center = [](UIElement &child, void *pv_center)
        {
            if (!std::holds_alternative<LayedOut>(child.position))
            {
                return;
            }
            float &parent_center = *(float *)pv_center;
            child.layout_pos.y = parent_center - child.size.y / 2.f;
        };
        forEachChild(parent, position_from_center, &parent_center);
    }
    void UI::arrangeChildrenInRowCenter(UIElementId element_id)
    {
        float content_width = totalChildrenWidth(element_id);

        UIElement &parent = elements.at(element_id);

        float pos_x = parent.pos.x + parent.size.x / 2.f - content_width / 2.f;

        UIElementId child_id = parent.first_child;
        while (child_id != NULL_ELEMENT)
        {
            UIElement &child = elements.at(child_id);
            if (!std::holds_alternative<LayedOut>(child.position))
            {
                child_id = child.sibling;
                continue;
            }

            pos_x += child.layout.margin.x * (child_id != parent.first_child);
            child.layout_pos.x = pos_x;
            pos_x += child.layout.margin.x + child.size.x;

            child_id = child.sibling;
        }
    }

    void UI::arrangeChildrenInRowLeft(UIElementId element_id)
    {
        float content_width = totalChildrenWidth(element_id);

        UIElement &parent = elements.at(element_id);

        float pos_x = parent.pos.x + parent.padding.x;

        UIElementId child_id = parent.first_child;
        while (child_id != NULL_ELEMENT)
        {
            UIElement &child = elements.at(child_id);
            child_id = child.sibling;
            if (!std::holds_alternative<LayedOut>(child.position))
            {
                continue;
            }
            child.layout_pos = {pos_x, parent.pos.y};
            pos_x += child.layout.margin.x + child.size.x;
        }
    }
    void UI::arrangeChildrenInRowRight(UIElementId element_id)
    {
        float content_width = totalChildrenWidth(element_id);

        UIElement &parent = elements.at(element_id);

        float pos_x = parent.pos.x + parent.size.x - parent.padding.x;

        UIElementId child_id = parent.first_child;
        while (child_id != NULL_ELEMENT)
        {
            UIElement &child = elements.at(child_id);
            if (!std::holds_alternative<LayedOut>(child.position))
            {
                child_id = child.sibling;
                continue;
            }
            child.layout_pos = {pos_x - child.size.x, parent.pos.y};
            pos_x -= child.layout.margin.x + child.size.x;

            child_id = elements.at(child_id).sibling;
        }
    }

    void UI::arrangeChildrenInColumnCenter(UIElementId element_id)
    {
        float content_height = totalChildrenHeight(element_id);

        UIElement &parent = elements.at(element_id);

        float pos_y = parent.scroll_offset.y + parent.pos.y + parent.size.y / 2.f - content_height / 2.f;
        auto position_from_center = [](UIElement &child, void *pv_pos_y)
        {
            float &pos_y = *(float *)pv_pos_y;
            if (!std::holds_alternative<LayedOut>(child.position))
            {
                return;
            }
            child.layout_pos.y = pos_y;
            pos_y += child.layout.margin.y + child.size.y;
        };
        forEachChild(parent, position_from_center, &pos_y);
    }

    void UI::arrangeChildrenInColumnTop(UIElementId element_id)
    {
        float content_width = totalChildrenWidth(element_id);

        UIElement &parent = elements.at(element_id);
        UIElementId child_id = parent.first_child;

        //! find first layed_out child
        while (child_id != NULL_ELEMENT &&
               !std::holds_alternative<LayedOut>(elements.at(child_id).position))
        {
            child_id = elements.at(child_id).sibling;
        }

        if (child_id == NULL_ELEMENT)
        {
            return;
        }

        float pos_y = parent.scroll_offset.y + parent.pos.y +
                      parent.size.y - parent.padding.y +
                      elements.at(child_id).layout.margin.y;
        while (child_id != NULL_ELEMENT)
        {
            UIElement &child = elements.at(child_id);
            if (!std::holds_alternative<LayedOut>(child.position))
            {
                child_id = child.sibling;
                continue;
            }

            pos_y -= child.layout.margin.y;
            child.layout_pos = {parent.pos.x, pos_y - child.size.y};
            pos_y -= child.layout.margin.y + child.size.y;

            child_id = child.sibling;
        }
    }

    void UI::arrangeChildrenInColumnBottom(UIElementId element_id)
    {
        float content_width = totalChildrenHeight(element_id);

        UIElement &parent = elements.at(element_id);

        float pos_y = parent.scroll_offset.y + parent.pos.y + parent.padding.y;

        UIElementId child_id = parent.first_child;
        while (child_id != NULL_ELEMENT)
        {
            UIElement &child = elements.at(child_id);
            if (!std::holds_alternative<LayedOut>(child.position))
            {
                child_id = child.sibling;
                continue;
            }
            pos_y += child.layout.margin.y * (child_id != parent.first_child);
            child.layout_pos = {parent.pos.x, pos_y};
            pos_y += child.layout.margin.y + child.size.y;

            child_id = elements.at(child_id).sibling;
        }
    }

    void UI::alignChildrenInColumnCenter(UIElementId element_id)
    {
        UIElement &parent = elements.at(element_id);

        float parent_center = parent.pos.x + parent.size.x / 2.f;
        auto position_from_center = [](UIElement &child, void *pv_center)
        {
            if (!std::holds_alternative<LayedOut>(child.position))
            {
                return;
            }
            float &parent_center = *(float *)pv_center;
            child.layout_pos.x = parent_center - child.size.x / 2.f;
        };
        forEachChild(parent, position_from_center, &parent_center);
    }

    UIElementId UI::getFromFreelist()
    {
        //! take id from free_list
        if (m_element_count == m_element_max_count)
        {
            m_freelist_head = m_element_max_count;
            m_element_max_count++;
        }
        m_element_count++;

        UIElementId new_id = m_freelist_head;
        m_freelist_head = elements.at(m_freelist_head).sibling;

        return new_id;
    }

    float UI::resizeWrapContentX(UIElementId element_id)
    {
        UIElement &element = elements.at(element_id);
        float total_w = totalChildrenWidth(element_id);
        element.size.x = total_w + 2 * element.padding.x;
        return element.size.x;
    }
    float UI::resizeWrapContentY(UIElementId element_id)
    {
        UIElement &element = elements.at(element_id);
        float total_h = totalChildrenHeight(element_id);
        element.size.y = total_h + 2 * element.padding.y;
        return element.size.y;
    }

    void UI::resizeChildrenToFit(UIElementId element_id)
    {
        UIElement &element = elements.at(element_id);
        float total_w = totalChildrenWidth(element_id);
        float total_h = totalChildrenHeight(element_id);
        float max_w = maxChildrenWidth(element_id);
        float max_h = maxChildrenHeight(element_id);
        float parent_w = element.size.x - 2 * element.padding.x;
        float parent_h = element.size.y - 2 * element.padding.y;

        auto resize_row = [=](UIElement &child)
        {
            float ratio = parent_w / total_w;
            child.size *= ratio;
        };
        auto resize_col = [=](UIElement &child)
        {
            float ratio = parent_h / total_h;
            child.size *= ratio;
        };

        forEachChild(element, resize_row);
    }

    float UI::dimensionValue(const Dimension &dim, UIElementId el_id) const
    {
        assert(el_id != NULL_ELEMENT);

        const UIElementId parent_id = elements.at(el_id).parent;

        struct Visitor
        {
            Visitor(const utils::Vector2f &parent_size,
                    const utils::Vector2f &window_size)
                : parent_size(parent_size),
                  window_size(window_size)
            {
            }

            float operator()(const ParentWidthRatio &dimension) const
            {
                return dimension.ratio * parent_size.x;
            }
            float operator()(const ParentHeightRatio &dimension) const
            {
                return dimension.ratio * parent_size.y;
            }
            float operator()(const WindowWidthRatio &dimension) const
            {
                return dimension.ratio * window_size.x;
            }
            float operator()(const WindowHeightRatio &dimension) const
            {
                return dimension.ratio * window_size.y;
            }
            float operator()(const AbsoluteLength &dimension) const
            {
                return dimension;
            }

            const utils::Vector2f parent_size;
            const utils::Vector2f window_size;

        } visitor{elements.at(parent_id).size, m_window->getSize()};

        return std::visit(visitor, dim);
    }

    utils::Vector2f UI::anchorPosition(UIElement &child, UIElement &parent, const ParentAnchor &anchor) const
    {
        switch (anchor.type)
        {
        case AnchorPosition::BottomLeft:
            return {
                parent.pos.x + parent.padding.x,
                parent.pos.y + parent.padding.y};
        case AnchorPosition::BottomCenter:
            return {
                parent.getCenter().x - child.size.x / 2.f,
                parent.pos.y + parent.padding.y};
        case AnchorPosition::BottomRight:
            return {
                parent.pos.x + parent.padding.x + parent.getContentSize().x - child.size.x,
                parent.pos.y + parent.padding.y};
        case AnchorPosition::TopLeft:
            return {
                parent.pos.x + parent.padding.x,
                parent.pos.y + parent.size.y - parent.padding.y - child.size.y};
        case AnchorPosition::TopCenter:
            return {
                parent.getCenter().x - child.size.x / 2.f,
                parent.pos.y + parent.size.y - parent.padding.y - child.size.y};
        case AnchorPosition::TopRight:
            return {
                parent.pos.x + parent.size.x - parent.padding.x - child.size.x,
                parent.pos.y + parent.size.y - parent.padding.y - child.size.y};
        case AnchorPosition::CenterLeft:
            return {
                parent.pos.x + parent.padding.x,
                parent.getCenter().y - child.size.y / 2.f};
        case AnchorPosition::Center:
            return {
                parent.getCenter().x - child.size.x / 2.f,
                parent.getCenter().y - child.size.y / 2.f};
        case AnchorPosition::CenterRight:
            return {
                parent.pos.x + parent.size.x - parent.padding.x - child.size.x,
                parent.getCenter().y - child.size.y / 2.f};
        default:
            return {0.f};
        }

        return {0.f};
    }

    void drawBoundingBox(Renderer &canvas, const UIElement &element)
    {
        utils::Vector2f ll = {element.pos.x, element.pos.y};
        utils::Vector2f rl = {element.pos.x + element.size.x, element.pos.y};
        utils::Vector2f lu = {element.pos.x, element.pos.y + element.size.y};
        utils::Vector2f ru = {element.pos.x + element.size.x, element.pos.y + element.size.y};

        Color c = element.mouse_hovered ? Color{0, 1, 0, 1} : Color{1, 1, 0, 1};

        canvas.drawLineBatched(ll, rl, 1, {0, 1, 1, 1});
        canvas.drawLineBatched(rl, ru, 1, {0, 1, 1, 1});
        canvas.drawLineBatched(ru, lu, 1, {0, 1, 1, 1});
        canvas.drawLineBatched(lu, ll, 1, {0, 1, 1, 1});

        utils::Vector2f padding = element.padding;
        //! padding box
        ll = {element.pos.x + padding.x,
              element.pos.y + padding.y};
        rl = {element.pos.x + element.size.x - padding.x,
              element.pos.y + padding.y};
        lu = {element.pos.x + padding.x,
              element.pos.y + element.size.y - padding.y};
        ru = {element.pos.x + element.size.x - padding.x,
              element.pos.y + element.size.y - padding.y};

        canvas.drawLineBatched(ll, rl, 1, c);
        canvas.drawLineBatched(rl, ru, 1, c);
        canvas.drawLineBatched(ru, lu, 1, c);
        canvas.drawLineBatched(lu, ll, 1, c);
    }

    AnimationComponent makeDisappearTopAnim(float duration)
    {
        ui::AnimationComponent anim;
        anim.duration = duration;
        anim.animation = [](ui::AnimationComponent &comp, ui::UIElement &el, float dt, double time)
        {
            el.pos_offset_y = ui::WindowHeightRatio{(float)(time / comp.duration)};
            return time < comp.duration;
        };
        return anim;
    }
    AnimationComponent makeDisappearBottomAnim(float duration)
    {
        ui::AnimationComponent anim;
        anim.duration = duration;
        anim.animation = [](ui::AnimationComponent &comp, ui::UIElement &el, float dt, double time)
        {
            el.pos_offset_y = ui::WindowHeightRatio{-(float)(time / comp.duration)};
            return time < comp.duration;
        };
        return anim;
    }
    AnimationComponent makeAppearFromTopAnim(float duration)
    {
        ui::AnimationComponent anim;
        anim.duration = duration;
        anim.animation = [](ui::AnimationComponent &comp, ui::UIElement &el, float dt, double time)
        {
            el.pos_offset_y = ui::WindowHeightRatio{(float)((comp.duration - time) / comp.duration)};
            if (time >= comp.duration)
            {
                el.pos_offset_y = ui::AbsoluteLength{0.f};
            }
            return time < comp.duration;
        };
        return anim;
    }
    AnimationComponent makeAppearFromBottomAnim(float duration)
    {
        ui::AnimationComponent anim;
        anim.duration = duration;
        anim.animation = [](ui::AnimationComponent &comp, ui::UIElement &el, float dt, double time)
        {
            el.pos_offset_y = ui::WindowHeightRatio{-(float)((comp.duration - time) / comp.duration)};
            return time < comp.duration;
        };
        return anim;
    }

    AnimationComponent makeDisappearLeftAnim(float duration)
    {
        ui::AnimationComponent anim;
        anim.duration = duration;
        anim.animation = [](ui::AnimationComponent &comp, ui::UIElement &el, float dt, double time)
        {
            el.pos_offset_x = ui::WindowWidthRatio{-(float)((time) / comp.duration)};
            return time < comp.duration;
        };
        return anim;
    }
    AnimationComponent makeDisappearRightAnim(float duration)
    {
        ui::AnimationComponent anim;
        anim.duration = duration;
        anim.animation = [](ui::AnimationComponent &comp, ui::UIElement &el, float dt, double time)
        {
            el.pos_offset_x = ui::WindowWidthRatio{(float)(time / comp.duration)};
            return time < comp.duration;
        };
        return anim;
    }
    AnimationComponent makeAppearFromLeftAnim(float duration)
    {
        ui::AnimationComponent anim;
        anim.duration = duration;
        anim.animation = [](ui::AnimationComponent &comp, ui::UIElement &el, float dt, double time)
        {
            el.pos_offset_x = ui::WindowWidthRatio{-(float)((comp.duration - time) / comp.duration)};
            return time < comp.duration;
        };
        return anim;
    }
    AnimationComponent makeAppearFromRightAnim(float duration)
    {
        ui::AnimationComponent anim;
        anim.duration = duration;
        anim.animation = [](ui::AnimationComponent &comp, ui::UIElement &el, float dt, double time)
        {
            el.pos_offset_x = ui::WindowWidthRatio{(float)((comp.duration - time) / comp.duration)};
            return time < comp.duration;
        };
        return anim;
    }

    AnimationComponent makePopupAnim(float duration)
    {

        ui::AnimationComponent anim;
        anim.duration = duration;
        anim.animation = [](ui::AnimationComponent &comp, ui::UIElement &el, float dt, double time)
        {
            double x = time / comp.duration;
            if (x > 0.5)
            {
                x = 1. - x;
            }
            el.size_offset_x = AbsoluteLength{(float)(2. * x)};
            el.size_offset_y = AbsoluteLength{(float)(2. * x)};
            return time < comp.duration;
        };
        return anim;
    }

    double easeInOutElastic(double x)
    {
        double c5 = (2.f * std::numbers::pi_v<double>) / 4.5;

        if (x == 0.)
        {
            return 0.;
        }
        if (x == 1.)
        {
            return 1.;
        }
        if (x < 0.5)
        {
            return -std::pow(2., 20. * x - 10.) * std::sin((20. * x - 11.125) * c5) / 2.;
        }

        return (std::pow(2., -20. * x + 10.) * std::sin((20. * x - 11.125) * c5)) / 2. + 1.;
    }

} // namespace ui