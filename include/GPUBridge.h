#pragma once

#include <cstdint>
#include <filesystem>

#include <boost/describe.hpp>

#include <Utils/Vector2.h>
#include <Color.h>

//! this file defines structs that exist on GPU and need to be used on CPU as well

using uint = uint32_t;
using vec2 = Vec2;
using vec4 = Color;

#ifndef CPP
#define CPP 1
#include "../Resources/Shaders/enemies/commonBindings.h"
#include "../Resources/Shaders/pathfinding/commonBindings.h"
#include "../Resources/Shaders/enemies/commonCombat.h"
#include "../Resources/Shaders/enemies/upgrades.h"
#endif // CPP

#define MAKE_GETSET_UINT(Type, Name, value_name, bit_offset, bit_count)                        \
    constexpr void set##Name(Type &entry, uint32_t new_value)                                  \
    {                                                                                          \
        entry.value_name = bitfieldInsert(entry.value_name, new_value, bit_offset, bit_count); \
    }                                                                                          \
    constexpr uint32_t get##Name(const Type &entry)                                            \
    {                                                                                          \
        return bitfieldExtract(entry.value_name, bit_offset, bit_count);                       \
    }

#define MAKE_GETSET2(Type, Name, field, bit_offset, bit_count, low, high)                        \
    constexpr void set##Name(Type &entry, float new_value)                                       \
    {                                                                                            \
        const float max_value = (float)((1u << (bit_count)) - 1u);                               \
        float normalized_value = std::clamp((new_value - (low)) / ((high) - (low)), 0.0f, 1.0f); \
        uint encoded_value = (uint)(std::round(normalized_value * max_value));                   \
        entry.field = bitfieldInsert(entry.field, encoded_value, (bit_offset), (bit_count));     \
    }                                                                                            \
    constexpr float get##Name(const Type &entry)                                                 \
    {                                                                                            \
        const float max_value = (float)((1u << (bit_count)) - 1u);                               \
        uint encoded_value = bitfieldExtract(entry.field, (bit_offset), (bit_count));            \
        return (low) + (float)(encoded_value) * (((high) - (low)) / max_value);                  \
    }

#define MAKE_GETSET(Type, Name, value_name, bit_offset, bit_count, scale) \
    MAKE_GETSET2(Type, Name, value_name, bit_offset, bit_count, 0.f, scale)

constexpr uint32_t bitfieldExtract(uint32_t value, uint32_t offset, uint32_t bits)
{
    const uint32_t mask = (bits >= 32) ? 0xFFFFFFFFu : ((1u << bits) - 1u);
    return (value >> offset) & mask;
}
constexpr uint32_t bitfieldInsert(uint32_t base, uint32_t insert, uint32_t offset, uint32_t bits)
{
    const uint32_t mask = ((bits >= 32) ? 0xFFFFFFFFu : ((1u << bits) - 1u)) << offset;
    return (base & ~mask) | ((insert << offset) & mask);
}
inline uint16_t packUnorm16(float v)
{
    v = std::clamp(v, 0.0f, 1.0f);
    return static_cast<uint16_t>(std::lround(v * 65535.0f));
}
inline float unpackUnorm16(uint16_t v)
{
    return static_cast<float>(v) / 65535.0f;
}
inline uint32_t packUnorm2x16(float x, float y)
{
    return static_cast<uint32_t>(packUnorm16(x)) |
           (static_cast<uint32_t>(packUnorm16(y)) << 16);
}
inline void unpackUnorm2x16(uint32_t packed, float &x, float &y)
{
    x = unpackUnorm16(static_cast<uint16_t>(packed & 0xFFFFu));
    y = unpackUnorm16(static_cast<uint16_t>(packed >> 16));
}
inline float glslMod(float x, float y)
{
    return x - y * std::floor(x / y);
}

struct UnitSentToGpu
{
    alignas(8) Vec2 focus_center;
    alignas(8) Vec2 focus_dir;
    float focus_radius = 0.f;
    float focus_angle_spread = 0.f;

    Vec2 pos;
    Vec2 vel;
    Vec2 orient;
    float radius;

    float damage;
    float attack_speed;
    float movement_speed;
    float max_health;

    uint32_t target_mode = CLOSEST_TARGET_SEARCH_MODE;
    uint32_t status = 0;
};

struct UnitGpu
{
    alignas(16) uint32_t agent_id;
    uint32_t cpu_id = 0u;

    uint32_t anim_state = 0;
    float anim_blend_time = 0.;
    float anim_state_time = 0.;
    float anim_offset = 0.;
    float anim_scale = 0.;
    float anim_offset_at_change;
    float anim_scale_at_change;

    float attack_anim_time = 0.f;
    float angle = 0.f;
    float turn_speed = 3.14;

    uint32_t status = 0;
    uint32_t padding1;
    uint32_t padding2;
    uint32_t padding3;
};

enum class BuildingType : uint32_t
{
    Wall = TOWER_TYPE_WALL,
    GunTower = TOWER_TYPE_GUN,
    PushTower = TOWER_TYPE_PUSH,
    FlameTower = TOWER_TYPE_FLAME,
    LaserTower = TOWER_TYPE_LASER,
    Healer = TOWER_TYPE_HEALER,
    MainBuilding = TOWER_TYPE_MAIN_BUILDING,
    Light = TOWER_TYPE_LIGHT,
    LightningTower = TOWER_TYPE_LIGHTNING,
    CollectorTower = TOWER_TYPE_COLLECTOR,
    FreezeTower = TOWER_TYPE_FREEZE,
    ForceTower = TOWER_TYPE_FORCE,
    Spawner = TOWER_TYPE_SPAWNER,
    RocketTower = TOWER_TYPE_ROCKET,
    ChainTower = TOWER_TYPE_CHAIN,
    CannonTower = TOWER_TYPE_CANNON,
    Count = TOWER_TYPES_COUNT
};

enum class EnemyType : uint32_t
{
    ExploderEnemy = AGENT_TYPE_EXPLODER_ENEMY,
    RunnerEnemy = AGENT_TYPE_RUNNER_ENEMY,
    Exploder2Enemy = AGENT_TYPE_EXPLODER2_ENEMY,
    Runner2Enemy = AGENT_TYPE_RUNNER2_ENEMY,
    SiegeEnemy = AGENT_TYPE_SIEGE_ENEMY,
    BossEnemy = AGENT_TYPE_BOSS_ENEMY,
};
BOOST_DESCRIBE_ENUM(EnemyType,
                    ExploderEnemy,
                    RunnerEnemy,
                    Exploder2Enemy,
                    Runner2Enemy,
                    SiegeEnemy,
                    BossEnemy);
enum class AgentType : uint32_t
{
    WallTower = AGENT_TYPE_WALL_TOWER,
    GunTower = AGENT_TYPE_GUN_TOWER,
    FlameTower = AGENT_TYPE_FLAME_TOWER,
    LaserTower = AGENT_TYPE_LASER_TOWER,
    HealerTower = AGENT_TYPE_HEALER_TOWER,
    MainBuilding = AGENT_TYPE_MAIN_BUILDING,
    LightTower = AGENT_TYPE_LIGHT_TOWER,
    FreezeTower = AGENT_TYPE_FREEZE_TOWER,
    SpawnerTower = AGENT_TYPE_SPAWNER_TOWER,
    ExploderEnemy = AGENT_TYPE_EXPLODER_ENEMY,
    RunnerEnemy = AGENT_TYPE_RUNNER_ENEMY,
    Exploder2Enemy = AGENT_TYPE_EXPLODER2_ENEMY,
    Runner2Enemy = AGENT_TYPE_RUNNER2_ENEMY,
    SiegeEnemy = AGENT_TYPE_SIEGE_ENEMY,
    BossEnemy = AGENT_TYPE_BOSS_ENEMY,
    RocketTower = AGENT_TYPE_ROCKET_TOWER,
    LightningTower = AGENT_TYPE_LIGHTNING_TOWER,
    GunUnit = AGENT_TYPE_GUN_UNIT,
    FlameUnit = AGENT_TYPE_FLAME_UNIT,
    RocketUnit = AGENT_TYPE_ROCKET_UNIT,
    LaserUnit = AGENT_TYPE_LASER_UNIT,
    LightningUnit = AGENT_TYPE_LIGHTNING_UNIT,
    ForceTower = AGENT_TYPE_FORCE_TOWER,
    ChainTower = AGENT_TYPE_CHAIN_TOWER,
    CannonTower = AGENT_TYPE_CANNON_TOWER,
    CollectorTower = AGENT_TYPE_COLLECTOR_TOWER,
    PushTower = AGENT_TYPE_PUSH_TOWER,
};
BOOST_DESCRIBE_ENUM(AgentType,
                    WallTower,
                    GunTower,
                    FlameTower,
                    LaserTower,
                    HealerTower,
                    MainBuilding,
                    LightTower,
                    FreezeTower,
                    SpawnerTower,
                    ExploderEnemy,
                    RunnerEnemy,
                    Exploder2Enemy,
                    Runner2Enemy,
                    SiegeEnemy,
                    BossEnemy,
                    RocketTower,
                    LightningTower,
                    GunUnit,
                    FlameUnit,
                    RocketUnit,
                    LaserUnit,
                    LightningUnit,
                    ForceTower,
                    ChainTower,
                    CannonTower,
                    CollectorTower,
                    PushTower)

struct SpawnerGPU
{
    alignas(8) uint32_t agent_id;

    uint32_t alive_count = 0u;
    uint32_t max_alive_count = 200u;

    float timer = 0.f;
    float lifetime = -1.f;

    float spawn_rate = 10.f;
    float day_spawn_rate_factor = 0.1f;
    float night_spawn_rate_factor = 1.f;

    uint32_t flowfield_id = 0u;

    float damage;
    float armor;
    float health;
    float range;
    float attack_speed;
    float speed;
    float inv_mass;
    float radius;
    uint32_t enemy_type;

    uint32_t generation;
    uint32_t type = 0u;
};

struct Shape
{
    alignas(16) Vec2 pos;
    Vec2 scale;

    float angle;
    float corner_radius;
    uint32_t data;
    uint32_t type;
};

struct ShapeCompressed
{
    uint32_t pos;
    uint32_t scale;
    uint32_t angle_corner_radius_type;
    uint32_t data;
};

MAKE_GETSET2(ShapeCompressed, PosX, pos, 0, 16, -1.f, 1.f);
MAKE_GETSET2(ShapeCompressed, PosY, pos, 16, 16, -1.f, 1.f);
MAKE_GETSET2(ShapeCompressed, ScaleX, scale, 0, 16, -1.f, 1.f);
MAKE_GETSET2(ShapeCompressed, ScaleY, scale, 16, 16, -1.f, 1.f);
MAKE_GETSET2(ShapeCompressed, Angle, angle_corner_radius_type, 0, 16, 0.f, 7.f);
MAKE_GETSET2(ShapeCompressed, CornerRadius, angle_corner_radius_type, 16, 10, 0.f, 1.f);
MAKE_GETSET_UINT(ShapeCompressed, Type, angle_corner_radius_type, 26, 6);

constexpr void setPos(ShapeCompressed &shape, vec2 pos)
{
    setPosX(shape, pos.x);
    setPosY(shape, pos.y);
}
constexpr vec2 getPos(const ShapeCompressed &shape)
{
    return vec2{
        getPosX(shape),
        getPosY(shape)};
}
constexpr void setScale(ShapeCompressed &shape, vec2 scale)
{
    setScaleX(shape, scale.x);
    setScaleY(shape, scale.y);
}
constexpr vec2 getScale(const ShapeCompressed &shape)
{
    return vec2{
        getScaleX(shape),
        getScaleY(shape)};
}
struct ShapeAnimation
{
    alignas(16) vec4 color;
    vec4 outline_color;

    vec2 pos;
    vec2 scale;

    float angle;
    uint outline_width_smooth_factor;
    float anim_t;
    uint depth;

    ShapeCompressed shape1;
    ShapeCompressed shape2;
};

MAKE_GETSET2(ShapeAnimation, OutlineWidth, outline_width_smooth_factor, 0, 16, 0.f, 1.f);
MAKE_GETSET2(ShapeAnimation, SmoothWidth, outline_width_smooth_factor, 16, 16, 0.f, 1.f);

struct AreaEffectApplier
{
    uint applier_agent_id;
    uint damage_instant_damage;
    uint duration_type_team_id;
    uint value1_value2;
};
MAKE_GETSET(AreaEffectApplier, Damage, damage_instant_damage, 0, 16, 1000.f);
MAKE_GETSET(AreaEffectApplier, InstantDamage, damage_instant_damage, 16, 16, 5000.f);
MAKE_GETSET_UINT(AreaEffectApplier, TeamId, duration_type_team_id, 0, 2);
MAKE_GETSET_UINT(AreaEffectApplier, Type, duration_type_team_id, 2, 10);
MAKE_GETSET(AreaEffectApplier, Duration, duration_type_team_id, 12, 20, 1000.f);
MAKE_GETSET(AreaEffectApplier, StatusValue1, value1_value2, 0, 16, 10.f);
MAKE_GETSET(AreaEffectApplier, StatusValue2, value1_value2, 16, 16, 10.f);

struct RadialAreaEffect
{
    alignas(16) vec2 pos;

    uint radius_angle;
    uint radius_speed_max_radius;
    uint angle_spread_max_angle;
    uint angle_speed_min_angle;

    uint lifetime_status_type;
    uint owner_agent_id;

    AreaEffectApplier applier;
};
MAKE_GETSET2(RadialAreaEffect, RadiusSpeed, radius_speed_max_radius, 0, 16, -10.f, 10.f);
MAKE_GETSET(RadialAreaEffect, MaxRadius, radius_speed_max_radius, 16, 16, 10.f);
MAKE_GETSET(RadialAreaEffect, Radius, radius_angle, 0, 16, 50.f);
MAKE_GETSET(RadialAreaEffect, Angle, radius_angle, 16, 16, 10.f);
MAKE_GETSET2(RadialAreaEffect, AngleSpeed, angle_speed_min_angle, 0, 16, -100.f, 100.f);
MAKE_GETSET(RadialAreaEffect, MinAngle, angle_speed_min_angle, 16, 16, 10.f);
MAKE_GETSET(RadialAreaEffect, MaxAngle, angle_spread_max_angle, 16, 16, 10.f);
MAKE_GETSET(RadialAreaEffect, AngleSpread, angle_spread_max_angle, 0, 16, 10.f);
MAKE_GETSET2(RadialAreaEffect, Lifetime, lifetime_status_type, 0, 20, -1.f, 1000.f);
MAKE_GETSET_UINT(RadialAreaEffect, Status, lifetime_status_type, 20, 12);

constexpr void setStatusBit(RadialAreaEffect &effect, uint offset)
{
    uint status = getStatus(effect);
    status |= (1u << offset);
    setStatus(effect, status);
}
constexpr void unsetStatusBit(RadialAreaEffect &effect, uint offset)
{
    uint status = getStatus(effect);
    status &= (~(1u << offset));
    setStatus(effect, status);
}
constexpr bool isStatusSet(const RadialAreaEffect &effect, uint offset)
{
    uint status = getStatus(effect);
    return (status & (1u << offset)) != 0u;
}

struct DamageEvent
{
    float damage;
    uint damage_type;
    uint applier_agent_id;
    uint receiver_agent_id;
};

struct AgentStats
{
    uint damage_dealt;
    uint overkill_damage;
    uint kill_count;
    uint healing_done;
};

constexpr int encodeDamage(float dmg)
{
    return int(std::round(dmg * HP_SCALE));
}
constexpr float decodeDamage(int fx)
{
    return float(fx) / HP_SCALE;
}

struct ProjectileGPU
{

    alignas(16) vec2 pos;
    vec2 vel;
    vec2 target_pos;

    uint target_id;
    uint shooter_agent_id;

    uint status = 0u;
    uint team_id = 0u;

    float damage;
    float radius;
    uint entity_id; //! id of a dummy agent used to synchronize position with other stuff
    float lifetime;

    uint type = BASIC_PROJECTILE_TYPE;
    uint last_hit_agent_index;

    uint value1 = 0;
    uint value2 = 0;
    uint value3 = 0;
    uint value4 = 0;
};

constexpr void setStatus(ProjectileGPU &proj, uint bit_position)
{
    proj.status |= (1u << bit_position);
}
constexpr bool isStatusSet(const ProjectileGPU &proj, uint bit_position)
{
    return (proj.status & (1u << bit_position)) != 0u;
}
constexpr void unsetStatus(ProjectileGPU &proj, uint bit_position)
{
    proj.status &= (~(1u << bit_position));
}
MAKE_GETSET(ProjectileGPU, BurnDamage, value1, 0, 16, 100.f)
MAKE_GETSET(ProjectileGPU, BurnDuration, value1, 16, 16, 10.f)
MAKE_GETSET(ProjectileGPU, SlowFactor, value2, 0, 8, 1.f)
MAKE_GETSET(ProjectileGPU, SlowDuration, value2, 8, 8, 10.f)
MAKE_GETSET(ProjectileGPU, StunDuration, value2, 16, 16, 10.f)
MAKE_GETSET(ProjectileGPU, ExplosionRadius, value3, 0, 16, CONFIG_TILE_DIM * 20.f)
MAKE_GETSET(ProjectileGPU, ExplosionDamage, value3, 16, 16, 1000.f)
MAKE_GETSET_UINT(ProjectileGPU, SplitCount, value4, 0, 8)
MAKE_GETSET_UINT(ProjectileGPU, HitPoints, value4, 8, 16)
MAKE_GETSET(ProjectileGPU, PushForce, value4, 16, 16, 100.f)


Upgrades defaultUpgrades();
void saveUpgrades(const Upgrades &upgrades, const std::filesystem::path &path);
Upgrades loadUpgrades(const std::filesystem::path &path);

extern Upgrades g_upgrades;