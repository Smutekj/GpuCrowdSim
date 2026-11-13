#ifndef UPGRADES_H
#define UPGRADES_H

#ifdef CPP
using uint = uint32_t;
using vec2 = Vec2;
#endif

struct BuildingUpgrade
{
    float max_health;
};

struct WallUpgrade
{
    float max_health; 
    float health_regen;
    uint explodes_on_death;
    float explosion_damage;
    float explosion_radius;
};

struct FlameTowerUpgrade
{
    float max_health;

    float base_range;
    float base_attack_speed;
    float burn_damage;
    float burn_duration;
    float slow_factor;
    float slow_duration;
};

struct ElectroTowerUpgrade
{
    float range;
    float damage;
    uint stuns_after_delay;
    float stun_delay; //! time before the stun happens
    float stun_duration;
    uint chain_count; 
    float chain_duration;
};

//! slows/freezes enemies in place 
struct FreezingTowerUpgrade
{
    float freeze_radius;
    float freeze_duration;
    uint freeze_count;
    uint frozen_unit_can_shatter_on_explosive_damage;
    float min_damage_for_shatter;
    float shatter_probability;
    uint can_freeze_mechanical;
};

//! shoots projectiles through the air that hit a focused target
struct MortarTowerUpgrade
{
    float max_health;

    uint explosion_damage;
    uint after_explosions_count;
    uint shoots_down;
    uint explosion_slow_factor;
    float explosion_slow_duration;
    float burn_damage;
    float burn_duration;
    float after_explosion_radius;
    float after_explosion_damage;
};

//! shoots explosive projectiles
struct GunTowerUpgrade
{
    float base_damage;
    float base_range;
    uint projectile_hit_points;
    uint projectile_damage;
    uint projectile_split_count;
    uint can_shoot_down;
    float projectile_after_explosion_probability; //! how likely the after-explosion is after killing blow
    float projectile_after_explosion_radius;
    float projectile_after_explosion_damage;
};

//! shoots plasma projectiles that can come pass agents 
struct PlasmaTowerUpgrade
{
    uint projectile_hit_points;
    uint projectile_damage;
    uint projectile_split_count;
    float projectile_after_explosion_radius;
    float projectile_after_explosion_damage;
};

struct LaserTowerUpgrade
{
    float laser_width;
    float range;
    float damage;
    uint bounces_off_walls;
    uint can_shoot_down;
    uint applies_burn;
    float burn_duration;
    float burn_damage;
    float cooldown;
    float attack_duration;
};
struct HealingTowerUpgrade
{
    float range;
    float damage;
    uint target_count;
    float attack_speed_increase;
    float damage_increase;
};
struct RocketTowerUpgrade
{
    float range;
    float damage;
    float attack_speed_increase;
    uint target_count;
    float damage_increase;
    float burn_damage;
    float slow_factor;
    bool can_shoot_air;
};

#ifdef GLSL

layout(std140, binding = DAMAGE_TABLE_UNIFORM_BINDING) uniform DamageTable 
{
    float u_damage_modifiers[2][2];
};

layout(std140, binding = UPGRADES_UNIFORM_BINDING) uniform Upgrades
{
    WallUpgrade u_wall_upgrades;
    GunTowerUpgrade u_gun_upgrades;
    LaserTowerUpgrade u_laser_upgrades;
    FlameTowerUpgrade u_flame_upgrades;
    MortarTowerUpgrade u_mortar_upgrades;
    FreezingTowerUpgrade u_freeze_upgrades;
    HealingTowerUpgrade u_heal_upgrades;
    ElectroTowerUpgrade u_electro_upgrades;
    RocketTowerUpgrade u_rocket_upgrades;
};
#endif //1 GLSL

#endif //UPGRADES_H