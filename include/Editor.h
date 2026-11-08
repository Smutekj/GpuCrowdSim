#pragma once

#include <cstdint>
#include <vector>
#include <filesystem>

#include "serializers.h"
#include "Chunk.h"
#include "EnemySystemGPU.h"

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
    uint32_t type;
    uint32_t status;
};
BOOST_DESCRIBE_STRUCT(AgentTemplate, (), (damage, attack_speed, armor, health, range, radius, inv_mass, speed, team_id, type, status));
inline AgentGPU makeAgent(AgentTemplate agent_data)
{
    return AgentGPU{};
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
    spawner_gpu.spawn_rate = spawner.lifetime;
    spawner_gpu.day_spawn_rate_factor = spawner.day_spawn_rate_factor;
    spawner_gpu.night_spawn_rate_factor = spawner.night_spawn_rate_factor;
    return spawner_gpu;
}

struct SpawnerMapSlot
{
    float spawn_time = 0.f;
    bool is_timed = false;
    float life_time;
    std::vector<SpawnerTemplate> spawners;
};
BOOST_DESCRIBE_STRUCT(SpawnerMapSlot, (), (spawn_time, is_timed, life_time));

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
struct FlowfieldTemplate
{
    std::vector<TileCoord> targets;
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

struct GameData
{
    Map map;
    std::vector<MapSlot> map_slots;
    std::vector<UnitCPU> units;
};

GameData importGameData(const nlohmann::json &data);
nlohmann::json exportGameData(const GameData &game, std::string map_filename);
std::vector<std::filesystem::path> readFilesFromDirectory(const std::filesystem::path &directory, const std::string &extension);
