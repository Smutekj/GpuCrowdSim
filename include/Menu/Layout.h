#pragma once

#include <limits>
#include <array>
#include <functional>
#include <deque>
#include <variant>

#include "SDL_events.h"

#include <Utils/Vector2.h>
#include <Rect.h>
#include <Color.h>

#include "ArrayOfLists.h"

class LayersHolder;
class Renderer;
class Assets;
class RenderTarget;

namespace ui
{
    constexpr std::size_t MAX_LAYOUT_ELEMENTS = 100;

    using UIElementId = uint32_t;
    struct UIElement;
    constexpr UIElementId NULL_ELEMENT = std::numeric_limits<UIElementId>::max();

    //!===============================================
    //!============DIMENSION TYPES SECTION============
    //!===============================================
    struct ParentWidthRatio
    {
        float ratio = 1.f;
    };
    struct ParentHeightRatio
    {
        float ratio = 1.f;
    };
    struct WindowWidthRatio
    {
        float ratio = 1.f;
    };
    struct WindowHeightRatio
    {
        float ratio = 1.f;
    };
    struct WidthRatio
    {
        float ratio = 1.f;
    };
    struct HeightRatio
    {
        float ratio = 1.f;
    };
    using AbsoluteLength = float;

    using Dimension = std::variant<
        ParentWidthRatio,
        ParentHeightRatio,
        WindowWidthRatio,
        WindowHeightRatio,
        AbsoluteLength>;

    //!===========================================
    //!============LAYOUT TYPES SECTION===========
    //!===========================================
    enum class PositionType
    {
        Absolute,       //! position is relative to window and we set the position ourselves
        AbsoluteParent, //! position is relative to parent and we set the position ourselves
        LayedOut,       //! parent is responsible for positioning
    };

    enum class AnchorPosition
    {
        BottomLeft,
        BottomCenter,
        BottomRight,
        CenterLeft,
        Center,
        CenterRight,
        TopLeft,
        TopCenter,
        TopRight,
    };

    //! layed out using predefined positions
    struct ParentAnchor
    {
        AnchorPosition type = AnchorPosition::Center;
        float factor = 1.f; //!< factor of displacement from center
    };

    //! layed out using offset from parent
    struct ParentOffset
    {
        Dimension offset_x = AbsoluteLength{0.f};
        Dimension offset_y = AbsoluteLength{0.f};
    };

    //! layed out using offset from window origin
    struct AbsoluteOffset
    {
        Dimension offset_x = AbsoluteLength{0.f};
        Dimension offset_y = AbsoluteLength{0.f};
    };

    enum class Alignment
    {
        Center, //! alignmd by centers
        Start,  //! aligned by left/top
        End,    //! aligned by right/bottom
    };

    //! how free space of a parent is used
    enum class Arrangement
    {
        Front,     //! all space is right
        Back,      //! all space is left
        FillSpace, //! overrides margins to leave no space (besides padding)
        Center,    //! equal space left/right
    };

    enum class LayoutDirection
    {
        Row,
        Column,
        Grid,
    };

    //! how children will be layed out
    //! all children will inherit this strategy unless they override it themselves
    struct LayoutStrategy
    {
        //! given by user
        LayoutDirection direction = LayoutDirection::Row;
        Arrangement arrangement = Arrangement::Center;
        Alignment alignment = Alignment::Center;

        utils::Vector2f margin = {0.f};
    };
    struct LayedOut
    {
        Dimension margin_x;
        Dimension margin_y;
    };
    //! we just take the .pos or .size value...
    struct None
    {
    };

    using PositionStrategy = std::variant<ParentOffset, AbsoluteOffset, ParentAnchor, LayedOut, None>;

    //!==========================================================
    //!================SIZE DETERMINATION SECTION================
    //!==========================================================
    struct WrapContent
    {
    };
    struct Calculated
    {
        float (*content_size)(const UIElement &el);
    };
    struct KeepAspect
    {
    };
    struct ForceAspect
    {
        float aspect;
    };

    using SizeStrategy = std::variant<
        AbsoluteLength,
        ParentWidthRatio,
        ParentHeightRatio,
        WindowWidthRatio,
        WindowHeightRatio,
        KeepAspect,
        ForceAspect,
        WrapContent,
        None,
        Calculated>;

    //!==============================================
    //!================EVENTS SECTION================
    //!==============================================
    enum class EventListenerResult
    {
        ConsumeEvent,
        Pass
    };
    enum class EventListenerType
    {
        Click = 0,
        MouseDown,
        MouseUp,
        MouseMotion,
        KeyUp,
        KeyDown,
        TextInput,
        FingerUp,
        FingerDown,
        FingerMotion,
        Count,
    };

    class UIElement;
    using EventListenerId = uint32_t;

    template <typename FnSignature>
    struct TypedCallback
    {
        template <typename... Args>
        auto operator()(Args &&...args) const
        {
            return fn(std::forward<Args>(args)...);
        }

        FnSignature *fn;
    };
    struct MouseClickCallback : TypedCallback<EventListenerResult(const SDL_MouseButtonEvent &, UIElement &, utils::Vector2f, void *)>
    {
    };
    struct MouseButtonDownCallback : TypedCallback<EventListenerResult(const SDL_MouseButtonEvent &, UIElement &, utils::Vector2f, void *)>
    {
    };
    struct MouseButtonUpCallback : TypedCallback<EventListenerResult(const SDL_MouseButtonEvent &, UIElement &, utils::Vector2f, void *)>
    {
    };
    struct MouseMotionCallback : TypedCallback<EventListenerResult(const SDL_MouseMotionEvent &, UIElement &, utils::Vector2f, void *)>
    {
    };
    struct MouseWheelCallback : TypedCallback<EventListenerResult(const SDL_MouseWheelEvent &, UIElement &, utils::Vector2f, void *)>
    {
    };
    struct MouseEnteredCallback : TypedCallback<EventListenerResult(UIElement &, utils::Vector2f, void *)>
    {
    };
    struct MouseLeftCallback : TypedCallback<EventListenerResult(UIElement &, utils::Vector2f, void *)>
    {
    };
    struct TextInputCallback : TypedCallback<EventListenerResult(const SDL_TextInputEvent &, UIElement &, void *)>
    {
    };
    struct KeyUpCallback : TypedCallback<EventListenerResult(const SDL_KeyboardEvent &, UIElement &, void *)>
    {
    };
    struct KeyDownCallback : TypedCallback<EventListenerResult(const SDL_KeyboardEvent &, UIElement &, void *)>
    {
    };
    using EventCallback = std::variant<
        MouseButtonUpCallback,
        MouseButtonDownCallback,
        MouseClickCallback,
        MouseMotionCallback,
        MouseWheelCallback,
        MouseEnteredCallback,
        MouseLeftCallback,
        TextInputCallback,
        KeyUpCallback,
        KeyDownCallback>;

    struct EventListener
    {
        EventCallback callback;

        void *data = nullptr;

        UIElementId element_id;

        EventListenerId next = NULL_ELEMENT;
        EventListenerId prev = NULL_ELEMENT;

        double last_click_time = 0.; //! for debouncing
    };

    //!==================================================
    //!================ANIMATIONS SECTION================
    //!==================================================
    using AnimationId = uint32_t;
    struct AnimationComponent
    {
        using AnimateFunc = bool (*)(AnimationComponent &, UIElement &, float, double);

        bool animate(UIElement &el, float dt)
        {
            time += dt;
            bool should_quit = animation(*this, el, dt, time);
            if (duration > 0. && time >= duration)
            {
                return false;
            }
            return should_quit;
        }

        utils::Vector2f offset = {0.f};
        utils::Vector2f size_offset = {0.f};

        double time = 0.;
        double duration = -1.; //!< negative means it's infinite?

        double (*easing)(double) = [](double x)
        { return x; };
        AnimateFunc animation = [](auto &, auto &, float, double)
        { return false; };

        AnimationId next = NULL_ELEMENT;
        AnimationId prev = NULL_ELEMENT;
    };
    //! EASING FUNCTIONS
    double easeInOutElastic(double x);

    struct DrawParams
    {
        LayersHolder &layers;
        Assets &assets;
        utils::Vector2f win_size;
        utils::Vector2f win_pos;
        int depth; //!< depth in the tree
    };

    struct UIElement
    {
        using DrawFunc = void (*)(const UIElement &element, DrawParams &params);

        LayoutStrategy layout;                  //<! how children will be layed out
        PositionStrategy position = LayedOut{}; //<! how I will be positioned
        utils::Vector2f layout_pos = {0.f};     //!< either calculated by parent if position = LayedOut or

        utils::Vector2f pos = {0.f}; //!< final position used in draw function
        utils::Vector2f size = {1.f};
        float angle = 0.f;

        //! these numbers are not used for layout but are offsets from it
        //! this is useful for animating i guess
        Dimension pos_offset_x = AbsoluteLength{0.f};
        Dimension pos_offset_y = AbsoluteLength{0.f};
        Dimension size_offset_x = AbsoluteLength{0.f};
        Dimension size_offset_y = AbsoluteLength{0.f};

        bool mouse_hovered = false;
        bool focused = false;
        bool mouse_held = false;
        bool draw_bounds = true;
        bool visible = true;
        bool scrollable = false;

        utils::Vector2f scroll_offset = {0.f};

        SizeStrategy size_strategy_x = None{};
        SizeStrategy size_strategy_y = None{};

        utils::Vector2f padding = {0.f};

        void *content = nullptr;

        //! pointers to tree elements
        UIElementId parent = NULL_ELEMENT;
        UIElementId first_child = NULL_ELEMENT;
        UIElementId prev_sibling = NULL_ELEMENT; //!< Circular
        UIElementId sibling = NULL_ELEMENT;      //!< linear, last is NULL_ELEMENT

        AnimationId animation_head_id = NULL_ELEMENT;    //!< pointer to head of animations list
        EventListenerId listener_head_id = NULL_ELEMENT; //!< pointer to head of animations list

        DrawFunc draw = [](const auto &, auto &) {};

        float getContentWidth() const
        {
            float content_size = size.x - 2 * padding.x;
            if (std::holds_alternative<Calculated>(size_strategy_x))
            {
                content_size = std::get<Calculated>(size_strategy_x).content_size(*this);
            }
            return content_size;
        }

        Rectf getBoundingBox() const
        {
            return {pos.x, pos.y, size.x, size.y};
        }
        float getContentHeight() const
        {
            float content_size = size.y - 2 * padding.y;
            if (std::holds_alternative<Calculated>(size_strategy_y))
            {
                content_size = std::get<Calculated>(size_strategy_y).content_size(*this);
            }
            return content_size;
        }
        utils::Vector2f getContentSize() const
        {
            return {getContentWidth(), getContentHeight()};
        };

        bool isLeaf() const
        {
            return first_child == NULL_ELEMENT;
        }

        bool contains(const utils::Vector2f &query) const
        {
            return query.x > pos.x &&
                   query.x < pos.x + size.x &&
                   query.y > pos.y &&
                   query.y < pos.y + size.y;
        }

        utils::Vector2f getCenter() const
        {
            return {pos.x + size.x / 2.f, pos.y + size.y / 2.f};
        }
    };

    class UI
    {
        struct EventStackData
        {
            UIElementId current_id;
            EventListenerResult result = EventListenerResult::Pass;
            bool going_down = true;
        };

    public:
        UI(RenderTarget &window);

        void handleEvent(const SDL_Event &event);
        void draw(DrawParams &params);
        void drawRecursion(Renderer &window, DrawParams params);
        void drawRecursion(Renderer &window, DrawParams &params, UIElementId id, int depth);
        void drawBoundingBoxes(Renderer &canvas, Assets &assets);

        std::pair<UIElement &, UIElementId> addElementToBack2(UIElementId parent_id);
        std::pair<UIElement &, UIElementId> addElementAsRightSibling2(UIElementId parent_id);

        UIElementId addElementToBack(UIElementId parent_id);
        UIElementId addElementToFront(UIElementId parent_id);
        UIElementId addElementAsRightSibling(UIElementId left_sibling_id);

        void removeElement(UIElementId element_id);

        //! runs for each elemnt in subtree including the root in BFS fashion
        void forEach(UIElementId root, std::function<void(UIElementId)> action);
        void forEach(UIElementId root, std::function<void(UIElement &)> action);

        UIElement &get(UIElementId id);

        void applyLayout(float dt);
        void applyLayoutSingle(UIElementId element_id, LayoutStrategy &parent_layout);
        void determineSize();
        void determineSize(UIElementId element_id);

        ui::AnimationId addAnimation(UIElementId element_id, AnimationComponent animation);
        void removeAnimation(AnimationId id, AnimationId &anim_list_head);
        void clearAnimations(UIElementId id);

        void addListener(UIElementId element_id, EventListener listener);
        void removeListener(EventListenerId id, EventListenerId &listener_list_head);
        void clearListeners(UIElementId id);

        float totalChildrenWidth(UIElementId query_id) const;
        float totalChildrenHeight(UIElementId query_id) const;
        float maxChildrenWidth(UIElementId query_id) const;
        float maxChildrenHeight(UIElementId query_id) const;

        UIElementId getId(const UIElement &) const;

        EventListenerId addClickCallback(UIElementId element_id,
                                         void (*callback)(utils::Vector2f));

    private:
        void updateAnimations(float dt);
        void updateAnimations(UIElementId element_id, float dt);
        void updateEvents(UIElementId element_id, float dt);

        void handleMouseButtonEvent(const SDL_MouseButtonEvent &event);
        void handleTextInputEvent(const SDL_TextInputEvent &event);
        void handleKeyboardEvent(const SDL_KeyboardEvent &event);
        void handleWheelEvent(const SDL_MouseWheelEvent &event);
        void handleMouseMotionEvent(const SDL_MouseMotionEvent &event);

        float resizeWrapContentX(UIElementId element_id);
        float resizeWrapContentY(UIElementId element_id);
        void resizeChildrenToFit(UIElementId element_id);

        float dimensionValue(const Dimension &dim, UIElementId el_id) const;

        void arrangeChildrenInRow(UIElementId element_id, Arrangement strategy);
        void arrangeChildrenInRowCenter(UIElementId element_id);
        void arrangeChildrenInRowLeft(UIElementId element_id);
        void arrangeChildrenInRowRight(UIElementId element_id);

        void arrangeChildrenInColumn(UIElementId element_id, Arrangement strategy);
        void arrangeChildrenInColumnCenter(UIElementId element_id);
        void arrangeChildrenInColumnTop(UIElementId element_id);
        void arrangeChildrenInColumnBottom(UIElementId element_id);

        void arrangeChildrenInGrid(UIElementId element_id, Arrangement strategy);
        void arrangeChildrenInGridCenter(UIElementId element_id);
        void arrangeChildrenInGridTop(UIElementId element_id);

        void alignChildrenInRowCenter(UIElementId element_id);
        void alignChildrenInColumnCenter(UIElementId element_id);

        void forEachChild(const UIElement &parent, const std::function<void(const UIElement &)> &action) const;
        void forEachChild(UIElement &parent, const std::function<void(UIElement &)> &action);
        void forEachChild(UIElement &parent, void (*action)(UIElement &, void *), void *data);

        utils::Vector2f anchorPosition(UIElement &child, UIElement &parent, const ParentAnchor &anchor) const;

        UIElementId getFromFreelist();

        bool checkChildrenConsistency(UIElementId parent_id) const;

    public:
        std::array<UIElement, 1000> elements;

    private:
        utils::ArrayOfLists<AnimationComponent, AnimationId, 1000> animations;
        utils::ArrayOfLists<EventListener, EventListenerId, 1000> listeners;

        UIElementId m_focused_element_id = NULL_ELEMENT;
        UIElementId m_root = 0;
        UIElementId m_freelist_head = 0;
        std::size_t m_element_count = 0;
        std::size_t m_element_max_count = 0;

        std::deque<UIElementId> m_to_visit;
        std::vector<EventStackData> m_event_stack;
        RenderTarget *m_window;
    };

    AnimationComponent makeDisappearTopAnim(float duration);
    AnimationComponent makeDisappearBottomAnim(float duration);
    AnimationComponent makeAppearFromTopAnim(float duration);
    AnimationComponent makeAppearFromBottomAnim(float duration);
    AnimationComponent makeAppearFromTopAnim(float duration);

    AnimationComponent makeDisappearLeftAnim(float duration);
    AnimationComponent makeDisappearRightAnim(float duration);
    AnimationComponent makeAppearFromLeftAnim(float duration);
    AnimationComponent makeAppearFromRightAnim(float duration);

    AnimationComponent makePopupAnim(float duration);

} // namespace ui
