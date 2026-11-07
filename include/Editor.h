#pragma once

#include <cstdint>
#include <vector>

#include "serializers.h"
#include "Chunk.h"
#include "EnemySystemGPU.h"

struct SpawnerMapSlot
{
    float spawn_time = 0.f;
    bool is_timed = false;
    float life_time;
    std::vector<SpawnerGPU> spawners;
};

struct AgentTemplate
{
    float damage;
    float attack_speed;
    float armor;
    float health;
    float range;
    float radius;
    float inv_mass;
    uint32_t team_id;
    uint32_t type;
    uint32_t status;
};
BOOST_DESCRIBE_STRUCT(AgentTemplate, (), (damage, attack_speed, armor, health, range, radius, inv_mass, team_id, type, status));
inline AgentGPU makeAgent(AgentTemplate agent_data)
{
    return AgentGPU{};
}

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
BOOST_DESCRIBE_STRUCT(SpawnerMapSlot, (), (spawn_time, is_timed, life_time, spawners));

struct GameData
{
    Map map;
    std::vector<MapSlot> map_slots;
    std::vector<UnitCPU> units;
};

GameData importGameData(const nlohmann::json &data);
nlohmann::json exportGameData(const GameData &game, std::string map_filename);
