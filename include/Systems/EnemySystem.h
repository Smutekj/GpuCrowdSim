#pragma once

#include <bitset>

#include "Components.h"
#include "System.h"
#include "Entity.h"
#include "Utils/ArrayOfLists.h"
#include "Chunk.h"
#include "PostBox.h"
#include "GameEvents.h"

class Renderer;
class LayersHolder;
class Assets;
class GameWorld;
class Game;
namespace collisions
{
    class CollisionSystem;
}

struct CombatEventTemplate
{
    float attack_duration;

    std::function<EntityId(EntityId)> on_attack;
};

struct CombatEventInstance
{
    float damage_type1;
    float damage_type2;

    uint32_t event_id;
};

//! determines how the agent gets it's next_nav_point
enum class MotionState : uint8_t
{
    Fighting,   //! standing still
    Chasing,    //! moving directly towards target
    Navigating, //! moving towards next nav pos
    Idle,       //! moving randomly around or something like that
    Flanking,   //! moving to a visible point around the target
    Avoiding,   //! moving so as to avoid Fighting enemies (not done yet)
    Moving,     //! moving towards a single point
    Searching,  //! ???
};

//! determines what enemies do (motion + attack)
enum class AgentAiState : uint8_t
{
    TargetVisible = 0,
    NeedsNextNavPoint = 1,
    Turning = 2,

    AvoidingStationary = 3,
    AvoidingStationaryRight = 4,

    PhasedMove = 5,

    PerformingAction = 6,
    InCombat = 7,
};

//! determines status effects + combat status of a attackable entity
enum class CombatState : uint16_t
{
    TargetVisible = 0,
    PerformingAction = 1,
    Chasing = 2,
    Turning = 4,
    Casting = 5,
    Burning = 6,
    Stunned = 7,
    Silenced = 8,
    PhasedMove = 9,
    TargetingBuilding = 10,
    InCombat = 11,
};

enum class EnemyType : uint8_t
{
    Player,
    Suicide,
    Blob,
    BigBlob,
    SuicideBlob,
    Shooter,
    SalvoShooter,
    Magi,
    Tower,
    Count
};

enum class AbilityId : uint8_t
{
    Fireball = 0,
    RedPlasmaBall,
    BluePlasmaBall,
    Rocket,
    Salvo,
    SuicideBoom,
    FrostPath,

    Count
};

using Target = std::variant<EntityId, utils::Vector2f>;
struct AgentComponent;
struct CombatComponent;

struct AbilityTemplate
{
    std::function<void(EntityId, CombatComponent &)> on_use = [](auto, auto &) {};
    std::function<void(EntityId, CombatComponent &)> on_start = [](auto, auto &) {};
    std::function<void(EntityId, CombatComponent &, float t)> while_casting = [](auto, auto &, float) {};

    float cast_time;
    float cooldown;
    float energy_cost;
    float range;
    float area_radius;

    bool targeted;
};

//! instance is created whenever an ability is being casted or is on cooldown
//! it needs to be erased if it's enemy dies
using AbilityInstanceId = uint32_t;
struct AbilityInstance
{
    EntityId owner;
    Target target;

    AbilityId id;

    float cast_timer = 0.f;
    float cooldown_timer = 0.f;
};

struct SalvoAbilityInstance : public AbilityInstance
{
    int shot_count = 0;
};
using AbilityVar = std::variant<AbilityInstance, SalvoAbilityInstance>;

struct EnemyAI
{
    std::function<void(EntityId)> on_death;
    std::function<void(EntityId)> on_low_hp;
    std::function<void(EntityId, AgentComponent &, CombatComponent &)> on_target_appearance = [](auto, auto &, auto &) {};
    std::function<void(EntityId, AgentComponent &, CombatComponent &)> on_target_disappearance = [](auto, auto &, auto &) {};
    std::function<void(EntityId, AgentComponent &, CombatComponent &)> on_nav_target_reached = [](auto, auto &, auto &) {};
};

struct ActionComponent;
struct CombatTemplate
{
    std::function<void(EntityId)> on_death;
    std::function<void(EntityId)> on_low_hp;
    std::function<void(EntityId, CombatComponent &)> on_target_appearance = [](auto, auto &) {};
    std::function<void(EntityId, CombatComponent &)> on_target_disappearance = [](auto, auto &) {};

    std::function<void(EntityId, CombatComponent &)> on_attack;
    std::vector<AbilityId> abilities;

    float vision_range = TILE_DIM * 10.f;
    float attack_range = TILE_DIM * 10.f;
    float attack_speed = 1;

    float resistance;

    float max_hp = 100.f;
    float max_shield;
    float max_speed = TILE_DIM * 3.f;
    float radius = TILE_DIM / 4.f;
};

//! contains data for agent motion + ai
struct AgentTemplate
{
    float boid_repulsion_strength = 0.1f;
    float boid_align_strength = 1.f;
    float boid_cohesion_strength = 0.f;
    float boid_target_strength = 1.f;
    float overlap_constraint_strength = 1.f;

    float vision_range = TILE_DIM * 10.f;

    float attack_range;
    float attack_rate;
    float turn_speed = 8.f;

    float health = 100.f;

    float radius = TILE_DIM / 4.f;

    float max_speed;

    EnemyAI ai;
};

enum StatusEffect2
{
    Stunned = 1 << 0,
    Burning = 1 << 1,
    Electrified = 1 << 2,
    Confused = 1 << 3,
    ForcedMovement = 1 << 4,
    Enraged = 1 << 5,
};

template <class T,
          typename = std::enable_if_t<std::is_enum_v<T>>>
struct BitField
{
    using ValueT = std::underlying_type_t<T>;

    template <T bit_pos>
    void setBit()
    {
        value |= ((ValueT)1u << ((ValueT)bit_pos));
    }
    template <T bit_pos>
    void unsetBit()
    {
        value &= ~((ValueT)1u << ((ValueT)bit_pos));
    }
    template <T bit_pos>
    void setBit(bool bit_value)
    {
        if (bit_value)
        {
            value |= ((ValueT)1u << ((ValueT)bit_pos));
        }
        else
        {
            value &= ~((ValueT)1u << ((ValueT)bit_pos));
        }
    }
    template <T bit_pos>
    bool isSet() const
    {
        return value & ((ValueT)1u << ((ValueT)bit_pos));
    }

private:
    ValueT value = 0; //! by default all bits are unset
};

using AbilityIndex = uint8_t;
static inline constexpr AbilityIndex NULL_ABILITY_INDEX = std::numeric_limits<AbilityIndex>::max();
using CombatCellListId = uint16_t;
static inline constexpr CombatCellListId NULL_COMBAT_CELL_LIST_ID = std::numeric_limits<CombatCellListId>::max();
struct CombatComponent
{
    inline static constexpr std::size_t COUNT = MAX_ENTITY_COUNT / 2;

    Vec2 pos;
    float radius = TILE_DIM * 0.25f;

    EntityId attack_target = NULL_ENTITY;

    uint8_t team_id = 0;

    float health = 100;
    float max_health = 100;

    float speed_change = 0.f;
    float speed_modifier = 1.f;

    float attack_range = 5.f * TILE_DIM;
    float vision_range = 6.f * TILE_DIM;
    float attack_rate = 1.f;

    float shield = 0.f;

    float electric_resistance = 0.f;
    float fire_resistance = 0.f;
    float radiation_resistance = 0.f;
    float physical_resistance = 0.f;

    CombatCellListId next = NULL_COMBAT_CELL_LIST_ID;
    EntityId targeted_by_list_head = NULL_ENTITY; //! head of list of all entities targetting this combat component (their targetes will be reset when this entity dies)

    BitField<CombatState> combat_state;
    uint8_t type = 0;

    std::function<void(EntityId, CombatComponent &)> on_target_appeared = [](auto, auto &) {};
    std::function<void(EntityId, CombatComponent &)> on_target_disappeared = [](auto, auto &) {};
};

struct AgentComponent
{
    inline static constexpr std::size_t COUNT = 3500;

    utils::Vector2f pos;
    utils::Vector2f vel;
    float radius;
    float target_dist;

    float vision_range = 10.f * TILE_DIM;
    float attack_range = 1.f * TILE_DIM;

    Vec2 goal_pos;     //! final move target (where I want to ultimately get)
    Vec2 next_nav_pos; //! next move target (where I am moving right now)

    float max_speed = TILE_DIM * 4.f;

    EnemyType type;
    MotionState motion_state = MotionState::Navigating;
    BitField<AgentAiState> combat_state;
    bool blocks = false;

    template <AgentAiState bit>
    void setStateBit(bool value)
    {
        combat_state.setBit<bit>(value);
    }

    template <AgentAiState bit>
    bool getStateBit() const
    {
        return combat_state.isSet<bit>();
    }
};

enum class GoalType
{
    KillEntity,
    ReachSpot,
    FollowLeader,
};
struct KillEntityGoal
{
    EntityId target;
};
struct ReachSpotGoal
{
    Vec2 spot_position;
};

struct Goal
{
    GoalType type;
    union
    {
        KillEntityGoal kill;
        ReachSpotGoal reach;
    };

    std::unordered_set<EntityId> subscribers; //! agents fullfilling this goal

    std::function<void(const Goal &, EntityId)> on_completion = nullptr;
};

//! responsible for selecting combat actions
struct ActionComponent
{
    float action_timer;
    float action_animation_duration = 1.f;

    std::vector<AbilityId> abilities;

    bool performing_action = false;
    bool attacking = false;

    uint8_t selected_ability_index = NULL_ABILITY_INDEX;
    uint8_t type = 0;

    std::function<void(EntityId, ActionComponent &, CombatComponent &)> on_action_finish = [](auto, auto &, auto &) {};
};

enum class BuildingType : uint8_t
{
    GunTower = 0,
    SlowTower,
    ExplosiveTower,
    MiningHub,
    LightTower,
    Heart,
};

struct BuildingComponent
{
    TileCoord pos;
    TileCoord size;

    BuildingType type;

    bool rotates = true;
    bool offensive = true;

    Vec2 worldPosition() const
    {
        return Vec2{pos} * TILE_DIM + Vec2{size} * TILE_DIM / 2.f - WORLD_CENTER;
    }
};

enum class TargetStrategy
{
    HighestHealth,
    LowestHealth,
    Closest,
    Furthest,
};

struct TowerComponent
{
    EntityId target = NULL_ENTITY;

    float damage = 10.f;
    float attack_speed = 1.f;
    float range = TILE_DIM * 6.f;
};

enum class ProjectileType : uint8_t
{
    BluePlasmaBall = 0,
    TowerPlasmaBall,
    RedPlasmaBall,
    Rocket,
    FireBall,
    Count
};
struct Projectile;
enum class ProjectileStatus : uint8_t
{
    Homing = 0, //! will steer towards the target
    Targeted,   //! will hit only the target
    Indestructible,
    BouncesFromWall,
    DiesFromWall,
};
struct ProjectileTemplate
{
    std::function<void(EntityId, Projectile &, CombatComponent &)> on_hit = [](auto, auto &, auto &) {};
    std::function<void(EntityId, TileCoord, TileType, Projectile &)> on_wall_hit = [](auto, auto, auto, Projectile &) {};

    std::function<void(EntityId, uint8_t, GameWorld &, LayersHolder &, Assets &)> factory = [](auto, auto, auto &, auto &, auto &) {};

    float damage = 10.f;
    float radius = TILE_DIM / 4.f;
    uint8_t start_hit_ponits = 1;
    float max_speed = TILE_DIM * 5.f;

    BitField<ProjectileStatus> status;
};
struct Projectile
{
    Vec2 pos;
    Vec2 vel;
    float radius = TILE_DIM / 4.f;
    float max_speed = TILE_DIM * 5.f;

    EntityId shooter = NULL_ENTITY;
    EntityId target = NULL_ENTITY;

    EntityId last_hit = NULL_ENTITY;

    uint8_t hit_points = 1; //! number of enemies this projectile can still hit
    uint8_t team_id = 0;
    std::underlying_type_t<ProjectileType> type;
    BitField<ProjectileStatus> status;
};
struct RayAttack;

enum class RayType : uint8_t
{
    FirePath = 0,
    SlowCircle,
    Count
};
struct RayTemplate
{
    std::function<void(EntityId, RayAttack &, CombatComponent &)> on_hit = [](auto, auto &, auto &) {};
    std::function<void(EntityId, RayAttack &, CombatComponent &)> on_tick = [](auto, auto &, auto &) {};
    std::function<void(EntityId, TileCoord, TileType, RayAttack &)> on_wall_hit = [](auto, auto, auto, RayAttack &) {};

    Vec2 start_scale;
    float tick_time = 1.f;
    Vec2 scale_change_speed = {0.f};
    float angle_change_speed = 0.f;
};
struct RayAttack
{
    Vec2 pos;
    Vec2 scale;
    Vec2 orient;
    EntityId shooter;
    float timer = 0.f;
    uint8_t team_id = 0;
    uint8_t type = 0;
};
struct ConeAttack
{
    Vec2 pos;
    float radius;
    float angle_spread;
};
using Attack = std::variant<Projectile, RayAttack, ConeAttack>;
enum class CombatEventType
{
    ProjectileHit,
    DamageDealt,
    CombatEntityDied,
    BuildingDestroyed,
    StatusAdded,
    StatusEnded,
};
struct ProjectileHit
{
    EntityId shooter;
    EntityId hit;
    uint8_t type;
};
struct DamageEvent
{
    float damage;
    EntityId attacker;
    EntityId target;
};
struct CombatEntityDied
{
    EntityId killer;
    EntityId id;
};

struct CombatEvent
{
    CombatEventType type;
    union
    {
        ProjectileHit projectile;
        CombatEntityDied death;
        DamageEvent damage;
    };
};

using GridId = uint32_t;
inline static constexpr uint8_t ENEMY_GRID_MAX_ENTRY_COUNT = 16;
inline static constexpr GridId ENEMY_GRID_SIZE = CHUNK_SIZE * 2;
inline static constexpr float ENEMY_GRID_CELL_DIM = TILE_DIM;
inline static constexpr float ENEMY_GRID_DIM = TILE_DIM * ENEMY_GRID_SIZE;

static inline constexpr float COMBAT_GRID_CELL_DIM = TILE_DIM * 5.f;
static inline constexpr GridId COMBAT_GRID_SIZE = 32;
static inline constexpr float COMBAT_GRID_DIM = COMBAT_GRID_CELL_DIM * COMBAT_GRID_SIZE;
static inline constexpr int MAX_PARTIES_COUNT = 2;

class EnemySystem
{
public:
    struct Item
    {
        AgentComponent datum;
        EntityId id;
    };

    //! buildings
    using BuildingId = uint16_t;
    static inline constexpr BuildingId NULL_BUILDING_ID = std::numeric_limits<BuildingId>::max();

    struct NavData
    {
        Vec2 next;
        Vec2 next_next;
        Vec2 target;
        bool needs_next = true;
    };
    enum class GoalType
    {
        ReachSpot,
        DestroyBuilding,
        KillEntity,
        None,
    };
    struct EnemyGoal
    {
        float time_since_start = 0.f;
    };

    struct ThreatTableEntry
    {
        float threat_value = 0.f;
        EntityId target = NULL_ENTITY;
    };
    struct TargetingData
    {
        float last_update_time = 0.f;
        std::array<ThreatTableEntry, 5> m_entries;
        uint8_t entry_count = 0;

        //! pointers in the targeted-by list
        EntityId prev = NULL_ENTITY;
        EntityId next = NULL_ENTITY;
    };

    struct CombatGridEntry
    {
        size_t count = 0;
        std::array<CombatCellListId, MAX_PARTIES_COUNT> list_heads;
    };

public:
    EnemySystem(GameWorld &world, collisions::CollisionSystem &collisions);

    void initialize(PostOffice &messenger, Game &game);

    void preUpdate(float dt, EntityArray &entities);
    void postUpdate(float dt, EntityArray &entities);
    void update(float dt, EntityArray &entities);

    void draw(LayersHolder &layers, Assets &assets);

    bool contains(EntityId id) const;
    AgentComponent &get(EntityId id);
    void insert(EntityId id, AgentComponent comp, CombatComponent comb_comp);
    void erase(EntityId id);

    void insertBuilding(EntityId id, BuildingComponent comp, CombatComponent comb_comp);
    bool eraseBuilding(EntityId id);

    bool hasCombat(EntityId id) const;
    CombatComponent &getCombat(EntityId id);
    void insertCombat(EntityId id, CombatComponent comp);

    EntityId findMostThreateningTarget(EntityId attacker, float radius = COMBAT_GRID_CELL_DIM);
    EntityId findMostThreateningTarget(EntityId attacker, CombatComponent &comb_comp, float radius = COMBAT_GRID_CELL_DIM);
    EntityId findMostThreateningVisibleTarget(EntityId attacker, float radius = COMBAT_GRID_CELL_DIM);
    EntityId findMostThreateningVisibleTarget(EntityId attacker, CombatComponent &comb_comp, float radius = COMBAT_GRID_CELL_DIM);
    void updateAgents(float dt, EntityArray &entities);
    void preventAgentsOverlap(float dt, EntityArray &entities);

    void setTarget(EntityId id, EntityId target);
    void checkTargetedByListConsistency() const;
    void eraseFromTargetedByList(EntityId id);

    void updateProjectiles(float dt, EntityArray &entities);
    void insertProjecitle(EntityId id, Projectile proj);
    void eraseProjecitle(EntityId id);
    void insertRay(EntityId id, RayAttack ray);

    template <class Callable>
    void forEachCombatNeighbour(Vec2 pos, uint8_t team_id, Callable &&callable);
    template <class Callable>
    void forEachCombatNeighbour(Vec2 pos, uint8_t team_id, Callable &&callable, float radius);

    void resetGrids();

public:
    GameWorld &m_world;
    collisions::CollisionSystem &m_collisions;

    PostBox<EntityDiedEvent> m_entity_death_listener;

    std::deque<CombatEventInstance> m_event_queue;

    std::array<CombatEventTemplate, 10> m_attacks;
    std::array<AbilityTemplate, (int)AbilityId::Count> m_ability_registry;
    utils::MultiComponentHolder<AbilityInstance, EntityId, MAX_ENTITY_COUNT, 4000> m_abilities;

    struct EnemyGridData
    {
        utils::Vector2f pos;
        utils::Vector2f vel;
        uint32_t comp_id;
        float size;
        bool is_stationary;
    };

    struct NeighbourGridEntry
    {
        std::array<EnemyGridData, ENEMY_GRID_MAX_ENTRY_COUNT> enemy_data;
        uint8_t count = 0;
    };
    //! the extra two position is for stuff outisde of grid to avoid if-jumps
    std::array<NeighbourGridEntry, ENEMY_GRID_SIZE * ENEMY_GRID_SIZE + 2> m_neighbour_grid;

    utils::Vector2f m_grid_center;

    std::array<AgentTemplate, (int)EnemyType::Count> m_enemy_templates;
    std::array<CombatTemplate, (int)EnemyType::Count> m_combat_templates;

    std::array<Item, AgentComponent::COUNT> m_components_array;
    std::array<uint32_t, MAX_ENTITY_COUNT> m_entity_component_id;
    std::size_t m_component_count = 0;

    float m_boid_repulsion_strength = 5.f;
    float m_boid_repulsion_radius = TILE_DIM;
    float m_boid_cohesion_strength = 0.f;
    float m_boid_align_strength = 10.f;
    float m_boid_target_strength = 5.f;
    float m_boid_avoid_obstacle_strength = 5.f;
    float m_boid_avoid_obstacle_dist = TILE_DIM;
    float m_boid_overlap_strength = 0.001f;
    float m_avoid_stationary_strength = 0.5f;
    float m_overlap_constraint_factor = 0.1f;

    float m_slow_factor = 6.f;

    std::array<NavData, MAX_ENTITY_COUNT> m_entity_nav_data;

    //! remember which grids were touched so that we can reset them (this can probably be done more efficiently)
    std::vector<uint32_t> m_enemy_grid_ids;
    std::vector<uint32_t> m_combat_grid_ids;

    PostOffice *m_messenger = nullptr;

    bool m_show_navpoints = false;
    bool m_show_health_bars = false;
    bool m_show_attack_targets = false;

    Components<BuildingComponent, 1000> m_buildings;

    Components<CombatComponent, 4000> m_combat_components;
    Components<ActionComponent, 4000> m_action_components;
    std::array<TargetingData, 4000> m_target_data;

    std::array<ProjectileTemplate, (int)ProjectileType::Count> m_projectile_templates;
    Components<Projectile, 4000> m_projectiles;
    std::array<RayTemplate, (int)RayType::Count> m_ray_templates;
    Components<RayAttack, 300> m_rays;

    PostBox<CombatEvent> m_combat_event_listener;
    std::deque<CombatEvent> m_combat_events;

    std::array<CombatGridEntry, COMBAT_GRID_SIZE * COMBAT_GRID_SIZE + 2> m_combat_grid;
};