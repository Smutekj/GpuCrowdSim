#include "PlayerState.h"

#include <unordered_set>

#include "nlohmann/json.hpp"

#include "serializers.h"

#include "Utils/Logging.h"
#include "Settings.h"
#include "SoundSystem.h"

std::array<AbilityEntry, (int) AbilityType::Count> g_abilities;
ShipRegistry g_ships;
PlayerState g_player_state;
AchievementsProgress g_achievements;
Campaign g_campaign;

ShipTemplate getTemplate(std::string ship_id) {
    auto it = std::find_if(begin(g_ships.ships), end(g_ships.ships), [ship_id](const ShipEntry &entry) {
        return ship_id == entry.id;
    });
    assert(it != end(g_ships.ships));
    return it->data;
}

void loadPlayerState(const nlohmann::json &ship_data, const nlohmann::json &player_data) {
    LOGI("Started loading player state.");

    using ab = AbilityType;
    //! initialize abilities
    AbilityEntry &rocket = g_abilities.at((int) ab::Rocket);
    AbilityEntry &boost = g_abilities.at((int) ab::Boost);
    AbilityEntry &bomb = g_abilities.at((int) ab::Bomb);
    AbilityEntry &boost_smash = g_abilities.at((int) ab::BoostSmash);
    AbilityEntry &slow_time = g_abilities.at((int) ab::TimeSlow);
    AbilityEntry &blast = g_abilities.at((int) ab::Blast);
    AbilityEntry &shield = g_abilities.at((int) ab::Shield);
    AbilityEntry &break_ability = g_abilities.at((int) ab::Break);
    AbilityEntry &shotgun = g_abilities.at((int) ab::Shotgun);
    rocket.icon_id = "UIRocket";
    rocket.text = "Rocket";
    boost.icon_id = "BoostButtonActive";
    boost.text = "Booster";
    bomb.icon_id = "UIBomb";
    bomb.text = "Bomb";
    boost_smash.icon_id = "BoostButton";
    boost_smash.text = "Shield Ram";
    slow_time.icon_id = "ClockButton";
    slow_time.text = "Time Slow";
    blast.icon_id = "UIBomb";
    blast.text = "Blast";
    shield.icon_id = "ShieldPickup";
    shield.text = "Shield";
    break_ability.icon_id = "BreakButton";
    break_ability.text = "Break";
    shotgun.icon_id = "UIRocket";
    shotgun.text = "Shotgun";
    assert(ship_data.contains("data"));

    const nlohmann::json &ship_list = ship_data.at("data");
    //! check there is no duplicate ship id
    std::unordered_set<std::string> ids;
    for (const nlohmann::json &ship: ship_list) {
        assert(ship.contains("id"));
        assert(!ids.contains(ship.at("id")));
        ids.insert(ship.at("id"));
    }

    g_ships.ships.clear();
    for (const nlohmann::json &ship_data: ship_list) {
        g_ships.ships.push_back(deserialize<ShipEntry>(ship_data));
    }

    if (!player_data.contains("shipCollection")) {
        LOGI("Player State does not contain any ships: Will add deafults");
        //! first time starting the game, the PlayerState file does not exist yet
        for (const nlohmann::json &ship: ship_list) {
            if (ship.value("unlockedByDefault", true)) {
                g_player_state.collection[ship.at("id")] = ShipUpgrades{};
            }
        }
        g_player_state.selected_ship_id = g_player_state.collection.begin()->first;
        return;
    }

    g_achievements = AchievementsProgress(player_data.at("achievements"));

    const nlohmann::json &ship_collection_data = player_data.at("shipCollection");
    //! add new ships
    for (const nlohmann::json &ship: ship_list) {
        if (ship.value("unlockedByDefault", true) &&
                !ship_collection_data.contains(ship.at("id"))) {
            g_player_state.collection[ship.at("id")] = ShipUpgrades{};
        }
    }

    for (const auto &[id, upgrade_data]: ship_collection_data.items()) {
        g_player_state.collection[id] = deserialize<ShipUpgrades>(upgrade_data);
    }

    if (!g_player_state.collection.contains(g_player_state.selected_ship_id)) {
        g_player_state.selected_ship_id = player_data.at("selectedShipId");
    }

    const nlohmann::json powerup_data = player_data.at("powerups");
    PowerUps powerups;
    powerups.perma_magnet = powerup_data["permaMagnet"];
    powerups.coin_multiplier = powerup_data["doubleCoins"];
    powerups.lives_count = powerup_data["extraLives"];
    powerups.extra_ammo = powerup_data["extraAmmo"];
    g_player_state.powerups = powerups;

    g_player_state.money = player_data.value("playerMoney", 0);
}

template<class ValT>
Upgrade<ValT>::Upgrade(const nlohmann::json &data)
        : min(data.at("min")),
          max(data.at("max")),
          maxLevel(data.at("maxLevel")) {
}

nlohmann::json PlayerState::exportJson() const {
    nlohmann::json player_state_data;

    nlohmann::json upgrades_data;
    for (const auto &[id, ship]: collection) {
        upgrades_data[id] = serialize(ship);
    }

    nlohmann::json powerup_data;
    powerup_data["permaMagnet"] = powerups.perma_magnet;
    powerup_data["doubleCoins"] = powerups.coin_multiplier;
    powerup_data["extraLives"] = powerups.lives_count;
    powerup_data["extraAmmo"] = powerups.extra_ammo;

    player_state_data["playerMoney"] = money;
    player_state_data["powerups"] = powerup_data;
    player_state_data["selectedShipId"] = selected_ship_id;
    player_state_data["shipCollection"] = upgrades_data;

    return player_state_data;
}

int PlayerState::getFuelLevel() const {
    if (!collection.contains(selected_ship_id)) {
        return 0;
    }
    return collection.at(selected_ship_id).fuelLevel;
}

int PlayerState::getHealthLevel() const {
    if (!collection.contains(selected_ship_id)) {
        return 0;
    }
    return collection.at(selected_ship_id).healthLevel;
}

int PlayerState::getTurnLevel() const {
    if (!collection.contains(selected_ship_id)) {
        return 0;
    }
    return collection.at(selected_ship_id).turnLevel;
}

int PlayerState::getTurnControlLevel() const {
    if (!collection.contains(selected_ship_id)) {
        return 0;
    }
    return collection.at(selected_ship_id).turnControlLevel;
}

int PlayerState::getAbilityLevel() const {
    if (!collection.contains(selected_ship_id)) {
        return 0;
    }
    return collection.at(selected_ship_id).ability1Level;
}

bool PlayerState::upgradeFuel() {
    int &level = collection.at(selected_ship_id).fuelLevel;
    int max_level = getTemplate(selected_ship_id).fuel.maxLevel;
    if (level >= max_level) {
        return false;
    }
    level++;
    return true;
}

bool PlayerState::upgradeHealth() {
    int &level = collection.at(selected_ship_id).healthLevel;
    int max_level = getTemplate(selected_ship_id).health.maxLevel;
    if (level >= max_level) {
        return false;
    }
    level++;
    return true;
}

bool PlayerState::upgradeTurn() {
    int &level = collection.at(selected_ship_id).turnLevel;
    int max_level = getTemplate(selected_ship_id).turn.maxLevel;
    if (level >= max_level) {
        return false;
    }
    level++;
    return true;
}

bool PlayerState::upgradeTurnControl() {
    int &level = collection.at(selected_ship_id).turnControlLevel;
    int max_level = getTemplate(selected_ship_id).turnControl.maxLevel;
    if (level >= max_level) {
        return false;
    }
    level++;
    return true;
}

bool PlayerState::upgradeAbility() {
    int &level = collection.at(selected_ship_id).ability1Level;
    int max_level = 5;
    if (level >= max_level) {
        return false;
    }
    level++;
    return true;
}

AchievementsProgress::AchievementsProgress(const nlohmann::json &data)
        : max_fuel_picked_up_count(data.value("max_fuel_picked_up_count", 0)),
          max_money_picked_up_count(data.value("max_money_picked_up_count", 0)),
          max_rocket_picked_up_count(data.value("max_rocket_picked_up_count", 0)),
          max_picked_up_count(data.value("max_picked_up_count", 0)),
          total_picked_up_count(data.value("total_picked_up_count", 0)),
          max_no_hit_time_wall(data.value("max_no_hit_time_wall", 0.f)),
          max_no_hit_time_obstacle(data.value("max_no_hit_time_obstacle", 0.f)),
          max_no_hit_time_bullet(data.value("max_no_hit_time_bullet", 0.f)),
          max_meteor_hit_count(data.value("max_meteor_hit_count", 0)),
          max_gates_speedup_count(data.value("max_gates_speedup_count", 0)),
          total_gates_speedup_count(data.value("total_gates_speedup_count", 0)),
          max_time(data.value("max_time", 0.f)),
          total_time(data.value("total_time", 0.f)),
          max_distance(data.value("max_distance", 0.f)),
          total_distance(data.value("total_distance", 0.f)),
          max_enemy_kills(data.value("max_enemy_kills", 0)),
          total_enemy_kills(data.value("total_enemy_kills", 0)),
          max_suicide_enemy_kills(data.value("max_suicide_enemy_kills", 0)),
          total_suicide_enemy_kills(data.value("total_suicide_enemy_kills", 0)),
          max_patrol_enemy_kills(data.value("max_patrol_enemy_kills", 0)),
          total_patrol_enemy_kills(data.value("total_patrol_enemy_kills", 0)),
          max_turret_kills(data.value("max_turret_kills", 0)),
          total_turret_kills(data.value("total_turret_kills", 0)),
          total_laser_hit_count(data.value("total_laser_hit_count", 0)),
          max_laser_hit_count(data.value("max_laser_hit_count", 0)),
          total_explosive_box_hits_survived(data.value("total_explosive_box_hits_survived", 0)),
          max_ufo_kills(data.value("max_ufo_kills", 0)),
          total_ufo_kills(data.value("total_ufo_kills", 0)),
          max_ufo_snipes(data.value("max_ufo_snipes", 0)),
          total_ufo_snipes(data.value("total_ufo_snipes", 0)),
          max_perfect_runs(data.value("max_perfect_runs", 0)),
          total_perfect_runs(data.value("total_perfect_runs", 0)) {
}

nlohmann::json AchievementsProgress::exportJson() const {
    nlohmann::json data;
    data["max_fuel_picked_up_count"] = max_fuel_picked_up_count;
    data["max_money_picked_up_count"] = max_money_picked_up_count;
    data["max_rocket_picked_up_count"] = max_rocket_picked_up_count;
    data["max_no_hit_time_wall"] = max_no_hit_time_wall;
    data["max_no_hit_time_obstacle"] = max_no_hit_time_obstacle;
    data["max_no_hit_time_bullet"] = max_no_hit_time_bullet;
    data["max_meteor_hit_count"] = max_meteor_hit_count;
    data["max_gates_speedup_count"] = max_gates_speedup_count;
    data["total_gates_speedup_count"] = total_gates_speedup_count;
    data["max_time"] = max_time;
    data["total_time"] = total_time;
    data["max_distance"] = max_distance;
    data["total_distance"] = total_distance;
    data["max_meteor_hit_count"] = max_meteor_hit_count;
    data["total_meteor_hit_count"] = total_meteor_hit_count;
    data["max_box_hit_count"] = max_box_hit_count;
    data["total_box_hit_count"] = total_box_hit_count;
    data["max_enemy_kills"] = max_enemy_kills;
    data["total_enemy_kills"] = total_enemy_kills;
    data["max_suicide_enemy_kills"] = max_suicide_enemy_kills;
    data["total_suicide_enemy_kills"] = total_suicide_enemy_kills;
    data["max_patrol_enemy_kills"] = max_patrol_enemy_kills;
    data["total_patrol_enemy_kills"] = total_patrol_enemy_kills;
    data["max_turret_kills"] = max_turret_kills;
    data["total_turret_kills"] = total_turret_kills;
    data["max_laser_hit_count"] = max_laser_hit_count;
    data["total_laser_hit_count"] = total_laser_hit_count;
    data["total_explosive_box_hits_survived"] = total_explosive_box_hits_survived;
    data["max_ufo_kills"] = max_ufo_kills;
    data["total_ufo_kills"] = total_ufo_kills;
    data["max_ufo_snipes"] = max_ufo_snipes;
    data["total_ufo_snipes"] = total_ufo_snipes;
    data["max_perfect_runs"] = max_perfect_runs;
    data["total_perfect_runs"] = total_perfect_runs;
    return data;
}

int PlayerState::totalUpgradesCount() const {
    ShipUpgrades upgrades = collection.at(selected_ship_id);
    return upgrades.turnControlLevel +
            upgrades.turnLevel +
            upgrades.speedLevel +
            upgrades.ability1Level +
            upgrades.healthLevel +
            upgrades.fuelLevel;
}

LevelId::LevelId(const std::string &filename, const std::string &name, int difficulty)
        : filename(filename),
          name(name),
          difficulty(difficulty) {
}

LevelId::LevelId(const nlohmann::json &level_id_data)
        : filename(level_id_data.value("filename", "Levels")),
          name(level_id_data.at("name")),
          difficulty(level_id_data.value("difficulty", 0)) {
}

Campaign::Campaign(const nlohmann::json &campaign_data)
        : selected_level_id(campaign_data.value("selectedLevel", 0)) {
    //  for (const auto &level_id_data : campaign_data.value("levelStates", nlohmann::json{}))
    //  {
    //    levels.emplace_back(level_id_data);
    //  }
}

nlohmann::json Campaign::exportJson() const {
    nlohmann::json json;
    json["levelStates"] = {};
    json["selectedLevel"] = selected_level_id;
    return json;
}

ActualShip PlayerState::getShip() const {
    assert(collection.contains(selected_ship_id));
    auto it = std::find_if(begin(g_ships.ships), end(g_ships.ships), [this](const ShipEntry &entry) {
        return selected_ship_id == entry.id;
    });

    assert(it != end(g_ships.ships));

    ShipTemplate ship_template = it->data;
    ShipUpgrades ship_upgrade = collection.at(selected_ship_id);

    ActualShip upgraded_ship;
    upgraded_ship.speed = ship_template.speed.getValue(ship_upgrade.speedLevel);
    upgraded_ship.turn = ship_template.turn.getValue(ship_upgrade.turnLevel);
    upgraded_ship.turnControl = ship_template.turnControl.getValue(ship_upgrade.turnControlLevel);
    upgraded_ship.fuel = ship_template.fuel.getValue(ship_upgrade.fuelLevel);
    upgraded_ship.boostFuelConsumption = ship_template.boostFuelConsumption.getValue(ship_upgrade.boostFuelConsumptionLevel);
    upgraded_ship.boostForce = ship_template.boostForce.getValue(ship_upgrade.boostForceLevel);
    upgraded_ship.boostControl = ship_template.boostControl.getValue(ship_upgrade.boostControlLevel);
    upgraded_ship.health = ship_template.health.getValue(ship_upgrade.healthLevel);
    upgraded_ship.ability1Level = ship_upgrade.ability1Level;
    upgraded_ship.ability2Level = ship_upgrade.ability2Level;
    upgraded_ship.breakFactor = ship_template.breakFactor;
    upgraded_ship.speedControl = ship_template.speedControl;
    upgraded_ship.slowFactor = ship_template.slowFactor;
    upgraded_ship.boostJumpFactor = ship_template.boostJumpFactor;
    upgraded_ship.mass = ship_template.mass;
    upgraded_ship.size = ship_template.size;
    upgraded_ship.ability1Id = ship_template.ability1Id;
    upgraded_ship.ability2Id = ship_template.ability2Id;
    upgraded_ship.ship_sprite_id = ship_template.shipSpriteId;

    return upgraded_ship;
}