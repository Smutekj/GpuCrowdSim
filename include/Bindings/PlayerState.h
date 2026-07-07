#pragma once

#include <cmath>
#include <unordered_map>

#include "nlohmann/json_fwd.hpp"
#include "boost/describe.hpp"

#include "Settings.h"

enum class AdRewardType
{
    Coins = 0,
    Life
};

template <class ValT>
struct Upgrade
{
    Upgrade() = default;
    Upgrade(ValT min, ValT max, int maxLevel)
        : min(min), max(max), maxLevel(maxLevel)
    {
    }
    Upgrade(const nlohmann::json &data);

    ValT getValue(int level) const
    {
        return std::lerp(min, max, (float)level / (float)maxLevel);
    }

    ValT min;
    ValT max;
    int maxLevel;
};
using UpgradeI = Upgrade<int>;
using UpgradeF = Upgrade<float>;
BOOST_DESCRIBE_STRUCT(UpgradeF, (), (min, max, maxLevel));
BOOST_DESCRIBE_STRUCT(UpgradeI, (), (min, max, maxLevel));

struct ShipTemplate
{
    UpgradeF speed;
    UpgradeF turn;
    UpgradeF turnControl;
    UpgradeF abilityLevel;
    UpgradeF fuel;
    UpgradeF boostFuelConsumption;
    UpgradeF boostForce;
    UpgradeF boostControl;
    UpgradeF health;
    float breakFactor;
    float speedControl;
    float slowFactor;
    float boostJumpFactor;
    float mass;
    float size;
    std::string ability1Id;
    std::string ability2Id;
    std::string shipSpriteId;
};
BOOST_DESCRIBE_STRUCT(ShipTemplate, (),
                      (
                          speed,
                          turn,
                          turnControl,
                          abilityLevel,
                          fuel,
                          boostFuelConsumption,
                          boostForce,
                          boostControl,
                          health,
                          breakFactor,
                          speedControl,
                          slowFactor,
                          boostJumpFactor,
                          mass,
                          size,
                          ability1Id,
                          ability2Id,
                          shipSpriteId));
struct ActualShip
{
    float speed;
    float turn;
    float turnControl;
    float fuel;
    float boostFuelConsumption;
    float boostForce;
    float boostControl;
    float health;
    float breakFactor;
    float speedControl;
    float slowFactor;
    float boostJumpFactor;
    float mass;
    float size;
    int ability1Level;
    int ability2Level;
    std::string ability1Id;
    std::string ability2Id;
    std::string ship_sprite_id;
};

struct ShipUpgrades
{
    int speedLevel = 0;
    int turnLevel = 0;
    int turnControlLevel = 0;
    int fuelLevel = 0;
    int boostFuelConsumptionLevel = 0;
    int boostForceLevel = 0;
    int boostControlLevel = 0;
    int healthLevel = 0;
    int ability1Level = 0;
    int ability2Level = 0;
};
BOOST_DESCRIBE_STRUCT(ShipUpgrades, (),
                      (
                          speedLevel,
                          turnLevel,
                          turnControlLevel,
                          fuelLevel,
                          boostFuelConsumptionLevel,
                          boostForceLevel,
                          healthLevel,
                          ability1Level,
                          ability2Level))
struct ShipEntry
{
    std::string id;
    bool unlockedByDefault = false;
    int price = 10000;
    ShipTemplate data;
};
BOOST_DESCRIBE_STRUCT(ShipEntry, (), (id, unlockedByDefault, price, data));

struct ShipRegistry
{
    std::vector<ShipEntry> ships;
};

struct ShipCollection
{
    std::unordered_map<std::string, ShipUpgrades> ship_upgrades;

    bool isUnlocked(const std::string &ship_id) const
    {
        return ship_upgrades.contains(ship_id);
    }
};
struct PowerUps
{
    bool perma_magnet = false;
    int coin_multiplier = 1;
    int lives_count = 1;
    bool extra_ammo = false;
};
BOOST_DESCRIBE_STRUCT(PowerUps, (), (perma_magnet, coin_multiplier, lives_count, extra_ammo))

struct PlayerState
{
    PlayerState() = default;

    nlohmann::json exportJson() const;

    int totalUpgradesCount() const;

    int getFuelLevel()const;
    int getHealthLevel()const;
    int getTurnLevel()const;
    int getTurnControlLevel()const;
    int getAbilityLevel()const;

    bool upgradeFuel();
    bool upgradeHealth();
    bool upgradeTurn();
    bool upgradeTurnControl();
    bool upgradeAbility();

    int money;

    std::unordered_map<std::string, ShipUpgrades> collection;
    std::string selected_ship_id;
    PowerUps powerups;

    ActualShip getShip() const;

    bool life_ad_played = false;
    int coin_reward = 500;
    AdRewardType ad_type = AdRewardType::Coins;
};

struct AchievementsProgress
{
    AchievementsProgress() = default;

    explicit AchievementsProgress(const nlohmann::json &data);

    nlohmann::json exportJson() const;

    int max_fuel_picked_up_count = 0;
    int total_fuel_picked_up_count = 0;
    int max_money_picked_up_count = 0;
    int total_money_picked_up_count = 0;
    int max_rocket_picked_up_count = 0;
    int total_rocket_picked_up_count = 0;
    int max_health_picked_up_count = 0;
    int total_health_picked_up_count = 0;
    int max_speed_picked_up_count = 0;
    int total_speed_picked_up_count = 0;
    int max_picked_up_count = 0;
    int total_picked_up_count = 0;
    int max_money_earned = 0;
    int total_money_earned = 0;
    int max_gates_speedup_count = 0;
    int total_gates_speedup_count = 0;
    float max_no_hit_time_obstacle = 0;
    float max_no_hit_time_wall = 0;
    float max_no_hit_time_bullet = 0;
    float max_time = 0;
    float total_time = 0;
    float max_distance = 0;
    float total_distance = 0;
    float max_damage_sustained = 0;
    int max_meteor_hit_count = 0;
    int total_meteor_hit_count = 0;
    int max_box_hit_count = 0;
    int total_box_hit_count = 0;
    int max_enemy_kills = 0;
    int total_enemy_kills = 0;
    int max_suicide_enemy_kills = 0;
    int total_suicide_enemy_kills = 0;
    int max_patrol_enemy_kills = 0;
    int total_patrol_enemy_kills = 0;
    int max_turret_kills = 0;
    int total_turret_kills = 0;
    int max_laser_hit_count = 0;
    int total_laser_hit_count = 0;
    int max_meteor_kills = 0;
    int total_meteor_kills = 0;
    int max_box_kills = 0;
    int total_box_kills = 0;
    int total_explosive_box_hits_survived = 0;
    int max_ufo_kills = 0;
    int total_ufo_kills = 0;
    int max_ufo_snipes = 0;
    int total_ufo_snipes = 0;
    int max_perfect_runs = 0;
    int total_perfect_runs = 0;
};

struct LevelId
{
    LevelId(const std::string &filename, const std::string &name, int difficulty);
    explicit LevelId(const nlohmann::json &level_id_data);

    std::string filename;
    std::string name;
    int difficulty;
};

struct Campaign
{
    Campaign() = default;
    explicit Campaign(const nlohmann::json &campaign_data);

    nlohmann::json exportJson() const;

    int selected_level_id = 0;
};

void loadPlayerState(const nlohmann::json &ship_data, const nlohmann::json &player_data);

#define DESCRIBED_ENUM(EnumName, FirstElement, ...) \
    enum class EnumName : uint8_t                   \
    {                                               \
        FirstElement = 0,                           \
        __VA_ARGS__                                 \
    };                                              \
    BOOST_DESCRIBE_ENUM(EnumName, FirstElement, __VA_ARGS__);

DESCRIBED_ENUM(AbilityType,
               Rocket,
               Boost,
               Bomb,
               Shield,
               BoostSmash,
               TimeSlow,
               Blast,
               Break,
               Shotgun,
               Count)

struct AbilityEntry
{
    using PriceCalculator = int (*)(int);
    std::string icon_id;
    std::string text;
    PriceCalculator price = nullptr;
};

template <class EnumType>
inline EnumType stringToEnum(const std::string &name, EnumType default_value)
{
    bool found = false;
    EnumType value = default_value;
    boost::mp11::mp_for_each<
        boost::describe::describe_enumerators<EnumType>>([&](auto D)
                                                         {
        if (!found && std::strcmp(D.name, name.c_str()) == 0) {
            found = true;
            value = D.value;
        } });
    return value;
}

extern std::array<AbilityEntry, (int)AbilityType::Count> g_abilities;
extern ShipRegistry g_ships;
extern PlayerState g_player_state;
extern AchievementsProgress g_achievements;
extern Campaign g_campaign;