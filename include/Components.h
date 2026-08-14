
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
    inline static constexpr std::size_t COUNT = 3000;

    utils::Vector2f offset = {0.f};
    bool is_absolute = false;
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

struct AttackInstance
{
    float damage_type1;
    float damage_type2;
};

struct AttackTemplate
{
    float attack_duration;
    std::function<EntityId(EntityId)> on_attack;
};

std::array<AttackTemplate, 10> ATTACKS;

enum class EnemyState : uint8_t
{
    Attacking,
    Chasing,
    Idle,
    Searching,
};

enum CombatState
{
    
    TargetVisible = 1 << 0,
    Attacking = 1 << 1,

};

enum class EnemyType : uint8_t
{
    Suicide,
    Blob,
    Shooter,
    Count
};

enum class AbilityId
{
     
};

using Target = std::variant<EntityId, utils::Vector2f>;

struct AbilityTemplate
{
    std::function<void(EntityId, Target)> on_use;

    float cast_time;
    float cooldown;
    float energy_cost;
};
std::array<AbilityTemplate, 2> g_ability_registry;

//! instance is created whenever an ability is being casted or is on cooldown
//! it needs to be erased if it's enemy dies
using AbilityInstanceId = uint32_t;
struct AbilityInstance
{
    EntityId owner;
    Target target;

    AbilityId id;

    float cast_timer;
    float cooldown_timer;
};
utils::ArrayList<AbilityInstance, AbilityInstanceId, 2000> g_abilities;


struct EnemyAI
{
    std::function<void(EntityId)> on_death;
    std::function<void(EntityId)> on_low_hp;
    std::function<void(EntityId, EntityId)> on_target_visible;
    std::function<void(EntityId, EntityId)> on_target_disappear;
};

struct EnemyTemplate
{
    EnemyAI ai;
    
    std::vector<AbilityId> abilities;
};

std::array<EnemyTemplate, (int)EnemyType::Count> g_enemies;

struct EnemyComponent
{
    inline static constexpr std::size_t COUNT = 1500;

    utils::Vector2f pos;
    utils::Vector2f vel;
    
    float vision_range = TILE_DIM*10.f;
    float attack_range = TILE_DIM*5.f;

    utils::Vector2f target_pos = {0, 0};
    EntityId target_id = NULL_ENTITY;

    float action_timer = 0.f;

    EnemyType type;
    EnemyState state = EnemyState::Idle;
    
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
    std::function<void()> on_reaching_target = []() {};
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

struct CombatEvent
{
    float damage;
    EntityId source;
    EntityId target;
};

struct CombatComponent
{
    inline static constexpr std::size_t COUNT = MAX_ENTITY_COUNT / 2;

    bool in_combat = false;
    EntityId target = NULL_ENTITY;

    float health = 100;
    float max_health = 100;

    float speed_change = 0.f;
    float speed_modifier = 1.f;

    float shield = 0.f;

    float electric_resistance = 0.f;
    float fire_resistance = 0.f;
    float radiation_resistance = 0.f;
    float physical_resistance = 0.f;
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
