#pragma once

#include <cstdint>
#include <vector>
#include <filesystem>

#include "serializers.h"
#include "Chunk.h"
#include "EnemySystemGPU.h"
#include "../Resources/Shaders/enemies/commonBindings.h"
#include "Agent.h"

struct AgentTemplate
{
    float damage;
    float attack_speed;
    float armor;
    float health;
    float range;
    float radius;
    float inv_mass;
    float speed;
    uint32_t team_id;
    AgentType type;
    uint32_t status;
};
BOOST_DESCRIBE_STRUCT(AgentTemplate, (), (damage, attack_speed, armor, health, range, radius, inv_mass, speed, team_id, type, status));
inline AgentGPU makeAgent(AgentTemplate agent_data)
{
    return AgentGPU{};
}
inline AgentTemplate makeDefaultAgent(AgentType agent_type, uint32_t team_id)
{
    AgentTemplate agent_data;
    agent_data.armor = agents::g_agent_bases.at(agent_type).armor;
    agent_data.damage = agents::g_agent_bases.at(agent_type).damage;
    agent_data.attack_speed = agents::g_agent_bases.at(agent_type).attack_speed;
    agent_data.armor = agents::g_agent_bases.at(agent_type).armor;
    agent_data.health = agents::g_agent_bases.at(agent_type).health;
    agent_data.range = agents::g_agent_bases.at(agent_type).range;
    agent_data.radius = agents::g_agent_bases.at(agent_type).radius;
    agent_data.inv_mass = agents::g_agent_bases.at(agent_type).inv_mass;
    agent_data.speed = agents::g_agent_bases.at(agent_type).speed;
    agent_data.status = agents::g_agent_bases.at(agent_type).status;
    agent_data.type = agent_type;
    agent_data.team_id = team_id;
    return agent_data;
}

struct SpawnerTemplate
{
    AgentTemplate spawnee;

    uint32_t flowfield_id = 0u;
    uint32_t max_alive_count = 200u;

    float lifetime = -1.f;

    float spawn_rate = 10.f;
    float day_spawn_rate_factor = 0.1f;
    float night_spawn_rate_factor = 1.f;
};
BOOST_DESCRIBE_STRUCT(SpawnerTemplate, (), (spawnee, flowfield_id, max_alive_count, lifetime, spawn_rate, day_spawn_rate_factor, night_spawn_rate_factor));

inline SpawnerGPU makeSpawner(SpawnerTemplate spawner)
{
    SpawnerGPU spawner_gpu;
    spawner_gpu.damage = spawner.spawnee.damage;
    spawner_gpu.armor = spawner.spawnee.armor;
    spawner_gpu.health = spawner.spawnee.health;
    spawner_gpu.range = spawner.spawnee.range;
    spawner_gpu.attack_speed = spawner.spawnee.attack_speed;
    spawner_gpu.speed = spawner.spawnee.speed;
    spawner_gpu.inv_mass = spawner.spawnee.inv_mass;
    spawner_gpu.radius = spawner.spawnee.radius;
    spawner_gpu.max_alive_count = spawner.max_alive_count;
    spawner_gpu.lifetime = spawner.lifetime;
    spawner_gpu.spawn_rate = spawner.spawn_rate;
    spawner_gpu.day_spawn_rate_factor = spawner.day_spawn_rate_factor;
    spawner_gpu.night_spawn_rate_factor = spawner.night_spawn_rate_factor;
    return spawner_gpu;
}

enum class SpawnerFlag : uint32_t
{
    DiesAfterSpawning = 1u << 0u, //! dies after spawning max_count if it is a building the building dies with it
    DiesAfterLifetime = 1u << 1u, //! dies after some lifetime, if it is a building, the building dies with it
    IsBuilding = 1u << 2u,        //! connected to a building (dies with the building)
    IsPeriodic = 1u << 3u,        //! spawns waves with some period
    LimitedByMaxCount = 1u << 4u, //! spawns only up to max_count
};

struct SpawnerMapSlot
{
    float life_time = 1.;
    Vec2 spawn_direction = {1, 1}; //! where the agents will be thrown when spawned
    SpawnerFlag flags;
    std::vector<SpawnerTemplate> spawners;
};
BOOST_DESCRIBE_STRUCT(SpawnerMapSlot, (), (life_time, spawn_direction, spawners));

//! each one slot lives on a map grid
//! it corresponds to a single agent on GPU
//! it can be either a spawner or a wall/tower
//! map slots are read at the start of the game and they add stuff on the map grid
struct MapSlot
{
    TileCoord grid_pos;
    TileCoord grid_size;

    AgentTemplate agent_data;

    BuildingType building_type;

    SpawnerMapSlot spawner_data;
};
BOOST_DESCRIBE_STRUCT(SpawnerGPU, (),
                      (max_alive_count,
                       lifetime,
                       spawn_rate,
                       day_spawn_rate_factor,
                       night_spawn_rate_factor,
                       flowfield_id,
                       damage,
                       armor,
                       health,
                       range,
                       attack_speed,
                       speed,
                       inv_mass,
                       radius,
                       enemy_type,
                       generation,
                       type));
BOOST_DESCRIBE_STRUCT(MapSlot, (), (grid_pos, grid_size, agent_data, building_type, spawner_data));

struct SpawnEnemiesEvent
{
    std::vector<TileCoord> tile_coords;
    float spawn_rate = 50.;
    uint32_t count = 50;
    uint32_t spawned_count = 0u;
    Vec2 init_vel = {1, 0};
    float health = 100;
    float enemy_radius = 0.3 * TILE_DIM;
    AgentType type = AgentType::ExploderEnemy;
    uint32_t goal_id = 0;
    uint32_t team_id = 1;
};
BOOST_DESCRIBE_STRUCT(SpawnEnemiesEvent, (), (tile_coords, spawn_rate, init_vel, health, enemy_radius, type, count, goal_id, team_id))

struct SpawnBuildingEvent
{
    TileCoord position;
    BuildingType type;
    uint32_t team_id = 1;
};
BOOST_DESCRIBE_STRUCT(SpawnBuildingEvent, (), (position, type, team_id))

struct SpawnSpawnerEvent
{
    TileCoord position;
    uint32_t team_id = 1;
    SpawnerMapSlot slot;
};
BOOST_DESCRIBE_STRUCT(SpawnSpawnerEvent, (), (position, team_id, slot))

struct ChangeMapEvent
{
    std::vector<TileCoord> erased_tile_coords;
    std::vector<std::pair<TileType, TileCoord>> inserted_tiles;
};
BOOST_DESCRIBE_STRUCT(ChangeMapEvent, (), (erased_tile_coords, inserted_tiles))

struct ChangeFlowfieldTargetsEvent
{
    uint32_t flowfield_id = 1u;
    std::vector<TileCoord> flowfield_target_coords;
};
BOOST_DESCRIBE_STRUCT(ChangeFlowfieldTargetsEvent, (), (flowfield_id, flowfield_target_coords))

using GameplayEventData = std::variant<
    SpawnBuildingEvent,
    ChangeFlowfieldTargetsEvent,
    SpawnEnemiesEvent,
    ChangeMapEvent>;
constexpr static inline std::array<const char *, std::variant_size_v<GameplayEventData>>
    GAME_EVENT_NAMES = {
        "Spawn Building",
        "Change Flowfield",
        "Spawn Wave",
        "Change Map",
};

struct GameplayEvent
{
    GameplayEventData data;
    uint32_t time_stamp = 0u;

    bool is_active = false;
    float event_duration = 20.f;
    bool show_icon = false;
    SpriteDrawable icon_sprite;
    std::string ui_text;
    utils::Vector2f icon_position;
    uint32_t finish_scheduler_id = 0u;
    uint32_t start_scheduler_id = 0u;
};

nlohmann::json serialize(const GameplayEvent &event);
GameplayEvent deserializeEvent(const nlohmann::json &event_data);

struct GameData
{
    Map map;
    std::array<std::vector<TileCoord>, MAX_FLOWFIELDS_COUNT> flowfield_targets;
    std::vector<MapSlot> map_slots;
    std::vector<UnitCPU> units;
    std::vector<GameplayEvent> events;
};

GameData importGameData(const nlohmann::json &data);
nlohmann::json exportGameData(const GameData &game, std::string map_filename);
std::vector<std::filesystem::path> readFilesFromDirectory(const std::filesystem::path &directory, const std::string &extension);


void makeHalo(GameData& data, utils::Vector2u size);