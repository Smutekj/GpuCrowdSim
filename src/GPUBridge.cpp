#include "GPUBridge.h"

#include "serializers.h"
#include <fstream>

Upgrades g_upgrades;

BOOST_DESCRIBE_STRUCT(WallUpgrade, (), (max_health, health_regen, explodes_on_death, explosion_damage, explosion_radius));
BOOST_DESCRIBE_STRUCT(FlameTowerUpgrade, (),
                      (max_health, base_range, base_attack_speed, burn_damage, burn_duration, slow_factor, slow_duration));
BOOST_DESCRIBE_STRUCT(ElectroTowerUpgrade, (),
                      (range, damage, stuns_after_delay, stun_delay, stun_duration, chain_count, chain_duration));
BOOST_DESCRIBE_STRUCT(FreezingTowerUpgrade, (),
                      (freeze_radius, freeze_duration, freeze_count, frozen_unit_can_shatter_on_explosive_damage,
                       min_damage_for_shatter, shatter_probability, can_freeze_mechanical));
BOOST_DESCRIBE_STRUCT(MortarTowerUpgrade, (),
                      (max_health, explosion_damage, after_explosions_count, shoots_down, explosion_slow_factor,
                       explosion_slow_duration, burn_damage, burn_duration, after_explosion_radius, after_explosion_damage));
BOOST_DESCRIBE_STRUCT(GunTowerUpgrade, (),
                      (base_damage, base_range, base_attack_speed, projectile_hit_points, projectile_damage, projectile_split_count,
                       projectile_after_explosion_probability, projectile_after_explosion_radius, projectile_after_explosion_damage));
BOOST_DESCRIBE_STRUCT(PlasmaTowerUpgrade, (),
                      (projectile_hit_points, projectile_damage, projectile_split_count,
                       projectile_after_explosion_radius, projectile_after_explosion_damage));
BOOST_DESCRIBE_STRUCT(LaserTowerUpgrade, (),
                      (laser_width, range, damage, bounces_off_walls, can_shoot_down, applies_burn,
                       burn_duration, burn_damage, cooldown, attack_duration));
BOOST_DESCRIBE_STRUCT(HealingTowerUpgrade, (),
                      (range, damage, target_count, attack_speed_increase, damage_increase));
BOOST_DESCRIBE_STRUCT(RocketTowerUpgrade, (),
                      (range, damage, attack_speed_increase, target_count, damage_increase,
                       burn_damage, slow_factor));
BOOST_DESCRIBE_STRUCT(Upgrades, (),
                      (wall_upgrades, gun_upgrades, laser_upgrades, flame_upgrades, mortar_upgrades,
                       freeze_upgrades, electro_upgrades, rocket_upgrades));

Upgrades defaultUpgrades()
{
    return Upgrades{
        .gun_upgrades = {
            .base_damage = 50.f,
            .base_range = 6.f * CONFIG_TILE_DIM,
            .projectile_hit_points = 1u,
            .projectile_damage = 50u,
            .projectile_split_count = 0u,
            .projectile_after_explosion_probability = 0.f,
            .projectile_after_explosion_radius = 0.f,
            .projectile_after_explosion_damage = 0.f,
        },
        .laser_upgrades = {
            .laser_width = CONFIG_TILE_DIM / 2.f,
            .range = 10.f * CONFIG_TILE_DIM,
            .damage = 100.f,
            .bounces_off_walls = 0u,
            .can_shoot_down = 0u,
            .applies_burn = 0u,
            .burn_duration = 0.f,
            .burn_damage = 0.f,
            .cooldown = 1.f,
            .attack_duration = 0.1f,
        },
        .flame_upgrades = {
            .max_health = 1000.f,
            .base_range = 6.f * CONFIG_TILE_DIM,
            .base_attack_speed = 120.f,
            .burn_damage = 10.f,
            .burn_duration = 3.f,
            .slow_factor = 0.8f,
            .slow_duration = 1.f,
        },
        .mortar_upgrades = {
            .max_health = 500.f,
            .explosion_damage = 100u,
            .after_explosions_count = 0u,
            .shoots_down = 1u,
            .explosion_slow_factor = 0u,
            .explosion_slow_duration = 0.f,
            .burn_damage = 0.f,
            .burn_duration = 0.f,
            .after_explosion_radius = 0.f,
            .after_explosion_damage = 0.f,
        },
        .freeze_upgrades = {
            .freeze_radius = 1.5f * CONFIG_TILE_DIM,
            .freeze_duration = 2.f,
            .freeze_count = 1u,
            .frozen_unit_can_shatter_on_explosive_damage = 0u,
            .min_damage_for_shatter = 0.f,
            .shatter_probability = 0.f,
            .can_freeze_mechanical = 0u,
        },
        .electro_upgrades = {
            .range = 8.f * CONFIG_TILE_DIM,
            .damage = 50.f,
            .stuns_after_delay = 1u,
            .stun_delay = 0.2f,
            .stun_duration = 1.f,
            .chain_count = 2u,
            .chain_duration = 0.1f,
        },
        .rocket_upgrades = {
            .range = 10.f * CONFIG_TILE_DIM,
            .damage = 300.f,
            .attack_speed_increase = 0.f,
            .target_count = 1u,
            .damage_increase = 0.f,
            .burn_damage = 10.f,
            .slow_factor = 0.8f,
        }};
}

void saveUpgrades(const Upgrades &upgrades, const std::filesystem::path &path)
{
    std::ofstream file(path);
    if (file)
    {
        file << serialize(upgrades).dump();
    }
}
Upgrades loadUpgrades(const std::filesystem::path &path)
{
    std::ifstream file(path);
    if (!file)
    {
        return defaultUpgrades();
    }

    nlohmann::json data;
    try
    {
        file >> data;
    }
    catch (const nlohmann::json::parse_error &)
    {
        return defaultUpgrades();
    }

    nlohmann::json defaults = serialize(defaultUpgrades());
    defaults.merge_patch(data);
    return deserialize<Upgrades>(defaults);
}