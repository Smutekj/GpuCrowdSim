#ifndef UPGRADES_H
#define UPGRADES_H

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

    float push_force;
    uint projectile_hit_points;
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
    float base_attack_speed;
    uint projectile_hit_points;
    uint projectile_damage;
    uint projectile_split_count;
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
};
struct CannonTowerUpgrade
{
    float range;
    float damage;
    float attack_speed_increase;
    float slow_factor;
    uint bounces_count;
    float stun_probability;
    float push_force;
};

#ifdef CPP
struct Upgrades
{
    alignas(16) WallUpgrade wall_upgrades;
    alignas(16) GunTowerUpgrade gun_upgrades;
    alignas(16) LaserTowerUpgrade laser_upgrades;
    alignas(16) FlameTowerUpgrade flame_upgrades;
    alignas(16) MortarTowerUpgrade mortar_upgrades;
    alignas(16) FreezingTowerUpgrade freeze_upgrades;
    alignas(16) ElectroTowerUpgrade electro_upgrades;
    alignas(16) RocketTowerUpgrade rocket_upgrades;
    alignas(16) CannonTowerUpgrade cannon_upgrades;
};
#endif //CPP

#ifdef GLSL
#define MAKE_UPGRADES(binding_slot) \
layout(std140, binding = binding_slot) uniform Upgrades\
{\
    WallUpgrade wall_upgrades;\
    GunTowerUpgrade u_gun_upgrades;\
    LaserTowerUpgrade u_laser_upgrades;\
    FlameTowerUpgrade u_flame_upgrades;\
    MortarTowerUpgrade u_mortar_upgrades;\
    FreezingTowerUpgrade u_freeze_upgrades;\
    ElectroTowerUpgrade u_electro_upgrades;\
    RocketTowerUpgrade u_rocket_upgrades;\
    CannonTowerUpgrade u_cannon_upgrades;\
};

#endif //GLSL

#endif //UPGRADES_H