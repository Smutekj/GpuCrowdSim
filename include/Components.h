
#pragma once

#include <functional>
#include <string>
#include <limits>
#include <variant>

#include "Rect.h"
#include "Color.h"
#include "Sprite.h"
#include "Sprites.h"
#include "BlurredRect.h"
#include "Utils/Vector2.h"

#include "Entity.h"

class Entity;

struct HealthComponent
{
    inline static constexpr std::size_t COUNT = 1000;

    float max_hp;
    float hp;
    float hp_regen;
};

class Scheduler;
struct TimedEventComponent
{
    inline static constexpr std::size_t COUNT = 1000;

    std::size_t event_id = std::numeric_limits<std::size_t>::max();
    Scheduler *p_scheduler = nullptr;
};

enum class AnimationId
{
    Shield,
    FrontShield,
    FrontShield2,
    BlueExplosion,
    PurpleExplosion,
    GermanFlag,
    GreenBeam,
};

struct AnimationComponent
{
    inline static constexpr std::size_t COUNT = 3000;

    std::string id;
    unsigned int texture_id = 0;
    float time = 0.;
    float cycle_duration = 1.;
    int current_frame_id = 0;
    int n_repeats_left = 1;
    Rect<float> tex_rect = {0, 0, 0, 0};
    utils::Vector2i texture_size = {1, 1};
};

struct ParentOffsetComponent
{
    inline static constexpr std::size_t COUNT = 8000;

    utils::Vector2f offset = {0.f};
    bool is_absolute = false;
    bool turns_with_parent = true;
};

struct IntegrationComponent
{
    inline static constexpr std::size_t COUNT = MAX_ENTITY_COUNT;
};

class Renderer;
struct SpriteComponent
{
    inline static constexpr std::size_t COUNT = 10000;

    Renderer *p_canvas = nullptr;
    ShaderProgram *p_shader = nullptr;
    SpriteDrawable sprite;
    TextureArray textures = {0, 0};
};
struct RectComponent
{
    inline static constexpr std::size_t COUNT = 10000;

    Renderer *p_canvas = nullptr;
    ShaderProgram *p_shader = nullptr;
    BlurredRect rect;
};

struct DeathCallbackComponent
{
    std::function<void(EntityId)> on_death;
};

struct BoidComponent
{
    inline static constexpr std::size_t COUNT = 1000;

    utils::Vector2f target_pos = {0, 0};
    utils::Vector2f acc = {0, 0};
    float avoid_radius;
    float align_radius;
    float avoid_strength = 250.f;
    float align_strength = 100.f;
};

struct TargetComponent
{
    inline static constexpr std::size_t COUNT = 1000;

    Entity *p_target = nullptr;
    utils::Vector2f target_pos;
    float targetting_strength = 0.25f;
    float target_radius = 0.05f; //! how close do i want to reach the target (negative to always follow the target)
    bool target_reached = false;
    std::function<void(EntityId)> on_reaching_target = [](EntityId) {};
};

struct AvoidMeteorsComponent
{
    inline static constexpr std::size_t COUNT = 1000;

    utils::Vector2f target_pos = {0, 0};
    utils::Vector2f pos = {0, 0};
    utils::Vector2f vel = {0, 0};
    utils::Vector2f acc = {0, 0}; //! resulting acceleration;
    float avoid_strength = 1000.f;
    float radius = 50.f;
};

struct MotionComponent
{
    inline static constexpr std::size_t COUNT = MAX_ENTITY_COUNT;

    float break_factor = 6.f;
    float max_vel = std::numeric_limits<float>::infinity();
    float max_acc = -1.f;
};

struct NavigationComponent
{
    inline static constexpr std::size_t COUNT = MAX_ENTITY_COUNT / 4;

    utils::Vector2f next;
    utils::Vector2f next_next;
    utils::Vector2f target;
    Entity *target_entity = nullptr;
    float radius;
    float strength = 1.;
    float obstacle_avoidance_strength = 1.;
    float obstacle_avoidance_distance = 0.0625;
    float vision_range = std::numeric_limits<float>::infinity();

    std::function<void(NavigationComponent &)> on_target_visible = [](auto &) {};
    std::function<void(NavigationComponent &)> on_target_disappear = [](auto &) {};
    std::function<void(NavigationComponent &)> on_target_reached = [](auto &) {};

    bool active = true;
    bool needs_next = true;
    bool target_visible = false;
    bool target_reached = false;
};

struct LifetimeComponent
{
    inline static constexpr std::size_t COUNT = MAX_ENTITY_COUNT / 2;

    float life_time;
    std::function<void(EntityId)> on_death = [](auto) {};
};

template <class CompT>
struct ComponentErasedEvent
{
    CompT data;
    EntityId id;
};

template <class CompT>
struct ComponentInsertedEvent
{
    CompT data;
    EntityId id;
};

struct TentacleLink
{
    float distance = 0.01025;
    float max_angle = 2.f * M_PIf;
    float collision_radius = 0.01f;

    Vec2 pos;
    Vec2 vel;
};

struct TentaclesComponent
{
    inline static constexpr std::size_t COUNT = 4000;

    float freq = 2.5f;
    float damp = 1.f;
    float r_factor = 0.5f;

    float wiggle_amplitude = 0.01;
    float wiggle_freq = 4.f;

    std::vector<TentacleLink> tentacles;
};

struct LightSourceComponent
{
    inline static constexpr std::size_t COUNT = 300;

    Color color = {100, 100, 100, 1.};
    float fall_off_distance1 = -0.2;
    float fall_off_distance2 = 0.;
    float radius;
};

struct MagnetComponent
{
    inline static constexpr std::size_t COUNT = 1000;

    EntityId target_id = NULL_ENTITY;
    float strength = 1.f;
    float radius = 1.f;
};