#include "Agent.h"

#include <algorithm>
#include <cassert>
#include <fstream>
#include <numbers>

#include <Utils/Logging.h>

#include "Chunk.h"
#include "PathfindingGPU.h"
#include "serializers.h"

namespace agents
{
    namespace
    {
        template <typename IdArray>
        void eraseId(IdArray &ids, uint32_t &count, AgentId cpu_id)
        {
            auto end = ids.begin() + count;
            auto it = std::find(ids.begin(), end, cpu_id);
            assert(it != end);
            if (it == end)
            {
                return;
            }

            --count;
            *it = ids[count];
        }
    }

    utils::EnumeratedArray<UnitCommonData, BuildingType, (uint32_t)BuildingType::Count> g_buildings_common;
    utils::EnumeratedArray<AgentBase, AgentType, AGENT_TYPES_MAX_COUNT> g_agent_bases;
    UnitArray g_units;
    EnemySimulationProperties s_simulation_properties;

    void loadDefaultAgentBases()
    {
        agents::g_agent_bases.at(AgentType::WallTower) = {
            .attack_speed = 0.,
            .damage = 0.,
            .health = 3000,
            .armor = 5,
            .range = 0,
            .speed = 0.,
            .armor_type = 0,
        };
        agents::g_agent_bases.at(AgentType::GunTower) = {
            .attack_speed = 2.5,
            .damage = 50.,
            .health = 500,
            .armor = 2,
            .range = 6 * TILE_DIM,
            .speed = 0.,
            .armor_type = 0,
        };
        agents::g_agent_bases.at(AgentType::FlameTower) = {
            .attack_speed = 120.,
            .damage = 2.,
            .health = 1000,
            .armor = 2,
            .range = 6 * TILE_DIM,
            .speed = 0.,
            .armor_type = 0,
        };
        agents::g_agent_bases.at(AgentType::LaserTower) = {
            .attack_speed = 1.,
            .damage = 100.,
            .health = 500,
            .armor = 2,
            .range = 10 * TILE_DIM,
            .speed = 0.,
            .armor_type = 0,
        };
        agents::g_agent_bases.at(AgentType::ChainTower) = {
            .attack_speed = 3.,
            .damage = 100.,
            .health = 500,
            .armor = 2,
            .range = 6 * TILE_DIM,
            .speed = 0.,
            .armor_type = 0,
        };
        agents::g_agent_bases.at(AgentType::HealerTower) = {
            .attack_speed = 1.,
            .damage = 200.,
            .health = 500,
            .armor = 2,
            .range = 6 * TILE_DIM,
            .speed = 0.,
            .armor_type = 0,
        };
        agents::g_agent_bases.at(AgentType::MainBuilding) = {
            .attack_speed = 0.,
            .damage = 0.,
            .health = 10000,
            .armor = 2,
            .range = 0 * TILE_DIM,
            .speed = 0.,
            .armor_type = 0,
        };
        agents::g_agent_bases.at(AgentType::CollectorTower) = {
            .attack_speed = 0.,
            .damage = 0.,
            .health = 1000,
            .armor = 1,
            .range = 8 * TILE_DIM,
            .speed = 0.,
            .armor_type = 0,
        };
        agents::g_agent_bases.at(AgentType::FreezeTower) = {
            .attack_speed = 0.4,
            .damage = 0.,
            .health = 1000,
            .armor = 0,
            .range = 6 * TILE_DIM,
            .speed = 0.,
            .armor_type = 0,
        };
        agents::g_agent_bases.at(AgentType::ForceTower) = {
            .attack_speed = 0.4,
            .damage = 10.,
            .health = 1000,
            .armor = 0,
            .range = 4 * TILE_DIM,
            .speed = 0.,
            .armor_type = 0,
        };
        agents::g_agent_bases.at(AgentType::RocketTower) = {
            .attack_speed = 0.5,
            .damage = 300.,
            .health = 500,
            .armor = 4,
            .range = 10. * TILE_DIM,
            .speed = 0,
            .armor_type = 0,
            .logic_type = 0,
        };
        agents::g_agent_bases.at(AgentType::LightningTower) = {
            .attack_speed = 0.5,
            .damage = 50.,
            .health = 600,
            .armor = 4,
            .range = 8. * TILE_DIM,
            .speed = 0,
            .armor_type = 0,
            .logic_type = 0,
        };
        agents::g_agent_bases.at(AgentType::PushTower) = {
            .attack_speed = 0.3,
            .damage = 10.,
            .health = 500,
            .armor = 0,
            .range = 10 * TILE_DIM,
            .speed = 0.,
            .armor_type = 0,
            .logic_type = 1,
        };
        agents::g_agent_bases.at(AgentType::GunUnit) = {
            .attack_speed = 2.0,
            .damage = 15.,
            .health = 500,
            .armor = 0,
            .range = 6 * TILE_DIM,
            .speed = TILE_DIM * 3,
            .armor_type = 0,
            .logic_type = 1,
        };
        agents::g_agent_bases.at(AgentType::LaserUnit) = {
            .attack_speed = 0.5,
            .damage = 100.,
            .health = 500,
            .armor = 0,
            .range = 10 * TILE_DIM,
            .speed = TILE_DIM * 3,
            .armor_type = 0,
            .logic_type = 1,
        };
        agents::g_agent_bases.at(AgentType::SpawnerTower) = {
            .attack_speed = 0.0,
            .damage = 0.,
            .health = 5000,
            .armor = 0,
            .range = 0 * TILE_DIM,
            .speed = 0.,
            .armor_type = 0,
        };
        agents::g_agent_bases.at(AgentType::ExploderEnemy) = {
            .attack_speed = 0.1,
            .damage = 200.,
            .health = 200,
            .armor = 0,
            .range = 5.5 * TILE_DIM,
            .speed = TILE_DIM * 2,
            .radius = TILE_DIM * 0.1,
            .armor_type = ARMOR_TYPE_CIRCLE,
            .logic_type = 0,
        };
        agents::g_agent_bases.at(AgentType::RunnerEnemy) = {
            .attack_speed = 1.0,
            .damage = 50.,
            .health = 100,
            .armor = 0,
            .range = 6.0 * TILE_DIM,
            .speed = TILE_DIM * 3,
            .radius = TILE_DIM * 0.15,
            .inv_mass = 2.,
            .armor_type = ARMOR_TYPE_TRIANGLE,
            .logic_type = 1,
        };
        agents::g_agent_bases.at(AgentType::BossEnemy) = {
            .attack_speed = 0.2,
            .damage = 50.,
            .health = 2000,
            .armor = 0,
            .range = 5.0 * TILE_DIM,
            .speed = TILE_DIM * 1.5,
            .radius = TILE_DIM * 0.40,
            .inv_mass = 0.,
            .armor_type = ARMOR_TYPE_SHIELD,
            .logic_type = 1,
        };
    }

    bool loadAgentBases(const std::filesystem::path &path)
    {
        std::ifstream file(path);
        if (!file)
        {
            return false;
        }

        nlohmann::json data;
        try
        {
            file >> data;
        }
        catch (const nlohmann::json::parse_error &)
        {
            return false;
        }

        if (!data.is_object())
        {
            LOGE("Agent bases JSON must be an object");
            return false;
        }

        for (auto it = data.begin(); it != data.end(); ++it)
        {
            const AgentType agent_type = stringToEnum<AgentType>(it.key(), AgentType::WallTower);
            if (enumToString(agent_type) != it.key())
            {
                LOGE("Unknown agent type in AgentBases.json: %s", it.key().c_str());
                return false;
            }
            const auto type = static_cast<std::size_t>(agent_type);

            nlohmann::json base_data = serialize(g_agent_bases[type]);
            base_data.merge_patch(it.value());
            g_agent_bases[type] = deserialize<AgentBase>(base_data);
        }
        return true;
    }

    bool loadBuildingsCommon(const std::filesystem::path &path)
    {
        std::ifstream file(path);
        if (!file)
        {
            return false;
        }

        nlohmann::json data;
        try
        {
            file >> data;
        }
        catch (const nlohmann::json::parse_error &)
        {
            return false;
        }

        if (!data.is_object())
        {
            LOGE("Building common data JSON must be an object");
            return false;
        }

        for (auto it = data.begin(); it != data.end(); ++it)
        {
            const BuildingType building_type = stringToEnum<BuildingType>(it.key(), BuildingType::Count);
            if (enumToString(building_type) != it.key())
            {
                LOGE("Unknown building type in BuildingsCommon.json: %s", it.key().c_str());
                return false;
            }

            const auto type = static_cast<std::size_t>(building_type);
            if (type >= g_buildings_common.size() || !it.value().is_object())
            {
                LOGE("Invalid building data in BuildingsCommon.json for: %s", it.key().c_str());
                return false;
            }

            nlohmann::json building_data = serialize(g_buildings_common[type]);
            building_data.merge_patch(it.value());
            g_buildings_common[type] = deserialize<UnitCommonData>(building_data);
        }
        return true;
    }

    void loadDefaultBuildingsCommon()
    {
        g_buildings_common[BuildingType::FlameTower] = {
            .angle_spread = 1.1f,
            .agent_type = AgentType::FlameTower,
            .grid_size = {2, 2},
            .tower_status = (1u << TOWER_STATUS_TURNS_IDLE) |
                            (1u << TOWER_STATUS_TURNS_TO_ENEMY) |
                            (1u << TOWER_STATUS_TURNS_WHILE_FIGHTING),
            .price = 400,
        };
        g_buildings_common[BuildingType::GunTower] = {
            .angle_spread = 0.1f,
            .agent_type = AgentType::GunTower,
            .grid_size = {1, 1},
            .tower_status = (1u << TOWER_STATUS_TURNS_IDLE) |
                            (1u << TOWER_STATUS_TURNS_TO_ENEMY) |
                            (1u << TOWER_STATUS_FIGHT_REQUIRES_AIM),
            .price = 150,
        };
        g_buildings_common[BuildingType::LaserTower] = {
            .angle_spread = 0.0f,
            .agent_type = AgentType::LaserTower,
            .grid_size = {2, 2},
            .tower_status = (1u << TOWER_STATUS_TURNS_IDLE) |
                            (1u << TOWER_STATUS_TURNS_TO_ENEMY) |
                            (1u << TOWER_STATUS_FIGHT_REQUIRES_AIM),
            .price = 500,
        };
        g_buildings_common[BuildingType::ChainTower] = {
            .angle_spread = 0.0f,
            .agent_type = AgentType::ChainTower,
            .grid_size = {2, 2},
            .tower_status = (1u << TOWER_STATUS_TURNS_IDLE) |
                            (1u << TOWER_STATUS_TURNS_TO_ENEMY) |
                            (1u << TOWER_STATUS_TURNS_WHILE_FIGHTING),
            .price = 200,
        };
        g_buildings_common[BuildingType::Healer] = {
            .angle_spread = 2.f * std::numbers::pi_v<float>,
            .agent_type = AgentType::HealerTower,
            .grid_size = {2, 2},
            .tower_status = 0u,
            .price = 300,
        };
        g_buildings_common[BuildingType::FreezeTower] = {
            .angle_spread = 2.f * std::numbers::pi_v<float>,
            .agent_type = AgentType::FreezeTower,
            .grid_size = {2, 2},
            .price = 500,
        };
        g_buildings_common[BuildingType::ForceTower] = {
            .angle_spread = 2.f * std::numbers::pi_v<float>,
            .agent_type = AgentType::ForceTower,
            .grid_size = {2, 2},
            .price = 300,
        };
        g_buildings_common[BuildingType::Wall] = {
            .angle_spread = 2.f * std::numbers::pi_v<float>,
            .agent_type = AgentType::WallTower,
            .grid_size = {1, 1},
            .price = 25,
        };
        g_buildings_common[BuildingType::MainBuilding] = {
            .angle_spread = 2.f * std::numbers::pi_v<float>,
            .agent_type = AgentType::MainBuilding,
            .grid_size = {4, 4},
            .price = 500,
        };
        g_buildings_common[BuildingType::Light] = {
            .angle_spread = 2.f * std::numbers::pi_v<float>,
            .agent_type = AgentType::LightTower,
            .grid_size = {3, 3},
            .price = 300,
        };
        g_buildings_common[BuildingType::RocketTower] = {
            .angle_spread = 2.f * std::numbers::pi_v<float>,
            .agent_type = AgentType::RocketTower,
            .grid_size = {2, 2},
            .tower_status = (1u << TOWER_STATUS_TURNS_IDLE) |
                            (1u << TOWER_STATUS_TURNS_TO_ENEMY) |
                            (1u << TOWER_STATUS_FIGHT_REQUIRES_AIM),
            .price = 500,
        };
        g_buildings_common[BuildingType::LightningTower] = {
            .angle_spread = 2.f * std::numbers::pi_v<float>,
            .agent_type = AgentType::LightningTower,
            .grid_size = {2, 2},
            .tower_status = (1u << TOWER_STATUS_TURNS_IDLE) |
                            (1u << TOWER_STATUS_TURNS_TO_ENEMY) |
                            (1u << TOWER_STATUS_TURNS_WHILE_FIGHTING) |
                            (1u << TOWER_STATUS_FIGHT_REQUIRES_AIM),
            .price = 500,
        };
        g_buildings_common[BuildingType::PushTower] = {
            .angle_spread = 2.f * std::numbers::pi_v<float>,
            .agent_type = AgentType::PushTower,
            .grid_size = {2, 2},
            .tower_status = (1u << TOWER_STATUS_TURNS_IDLE) |
                            (1u << TOWER_STATUS_TURNS_TO_ENEMY) |
                            (1u << TOWER_STATUS_TURNS_WHILE_FIGHTING) |
                            (1u << TOWER_STATUS_FIGHT_REQUIRES_AIM),
            .price = 500,
        };
        g_buildings_common[BuildingType::CollectorTower] = {
            .angle_spread = 2.f * std::numbers::pi_v<float>,
            .agent_type = AgentType::CollectorTower,
            .grid_size = {2, 2},
            .tower_status = 0u,
            .price = 50,
        };
    }

    EnemySimulationProperties::EnemySimulationProperties()
        : m_slow(0.50f),
          m_cpu_unit_slow(12.5f),
          m_max_particle_vel(3.f * TILE_DIM),
          m_max_particle_acc(10000.f),
          m_repulsion_force(1.0f),
          m_agent_repulsion_factor(0.05),
          boid_push_strength(10.0f),
          boid_align_strength(10.0f),
          solver_iterations(3),
          push_iterations(1),
          gpu_solver_iterations(3)
    {
    }

    uint32_t insertTowerCPU(Vec2 pos, uint32_t type, float radius)
    {
        uint32_t new_cpu_id = popUnitCpuId();
        if (new_cpu_id == NULL_UNIT_ID)
        {
            return NULL_UNIT_ID;
        }

        UnitCPU &unit = g_units.units[new_cpu_id];
        unit.pos = pos;
        unit.radius = radius;
        unit.flags.set<UnitFlags::Building>();
        g_units.registerUnit(new_cpu_id);

        g_units.gpu[new_cpu_id].pos = pos;
        g_units.gpu[new_cpu_id].vel = {0.f};
        g_units.gpu[new_cpu_id].focus_center = pos;
        g_units.gpu[new_cpu_id].radius = radius;
        g_units.gpu[new_cpu_id].status = 0;

        return new_cpu_id;
    }
    uint32_t insertUnitCPU(Vec2 pos, uint32_t type, float radius)
    {
        uint32_t new_cpu_id = popUnitCpuId();
        if (new_cpu_id == NULL_UNIT_ID)
        {
            return NULL_UNIT_ID;
        }

        g_units.units[new_cpu_id].pos = pos;
        g_units.units[new_cpu_id].radius = radius;
        g_units.units[new_cpu_id].flags.set<UnitFlags::Simulated>();
        g_units.registerUnit(new_cpu_id);

        g_units.gpu[new_cpu_id].pos = pos;
        g_units.gpu[new_cpu_id].vel = {0.f};
        g_units.gpu[new_cpu_id].radius = radius;

        return new_cpu_id;
    }

    uint32_t popUnitCpuId()
    {
        uint32_t new_unit_id = g_units.freelist_head;
        if (g_units.freelist_head != NULL_UNIT_ID)
        {
            g_units.freelist_head = g_units.units[new_unit_id].next_free_id;
        }
        else
        {
            if (g_units.max_count >= MAX_UNITS_COUNT)
            {
                return NULL_UNIT_ID;
            }
            new_unit_id = g_units.max_count + 1;
            g_units.max_count++;
        }

        g_units.alive_cpu_ids.at(g_units.alive_count) = new_unit_id;
        g_units.alive_count++;

        g_units.units[new_unit_id] = UnitCPU{};
        g_units.gpu[new_unit_id] = UnitSentToGpu{};
        return new_unit_id;
    }

    void pushUnitCpuId(uint32_t cpu_id)
    {
        g_units.units[cpu_id].flags = {};
        g_units.units[cpu_id].next_free_id = g_units.freelist_head;
        g_units.freelist_head = cpu_id;

        eraseId(g_units.alive_cpu_ids, g_units.alive_count, cpu_id);
    }

    void onUnitErasedOnGpu(uint32_t cpu_id)
    {
        UnitCPU unit = g_units.units.at(cpu_id);
        if (unit.isBuilding())
        {
            const BuildingCPU &building = g_units.buildings.at(cpu_id);
            TileCoord grid_pos = building.grid_pos;
            TileCoord grid_size = building.grid_size;
            for (uint32_t diy = 0; diy < grid_size.y; ++diy)
            {
                for (uint32_t dix = 0; dix < grid_size.x; ++dix)
                {
                    TileCoord coord = grid_pos + TileCoord{dix, diy};
                    if (g_map.tileAt(coord).type == TileType::Building)
                    {
                        g_map.setTileAt(coord, Tile{TileType::None, TileDir::Center});
                        g_map.tileAt(coord).navigable = 0u;
                    }
                }
            }
            if (building.type == TOWER_TYPE_LIGHT || building.type == TOWER_TYPE_MAIN_BUILDING)
            {
                pathfinding::eraseFlowfieldTarget(grid_pos, 0);
            }
        }

        if (unit.isPlayer())
        {
            eraseId(g_units.alive_player_cpu_ids, g_units.player_count, cpu_id);
        }
        if (unit.isBuilding())
        {
            eraseId(g_units.alive_building_cpu_ids, g_units.buildings_count, cpu_id);
        }
        if (unit.isSimulated())
        {
            eraseId(g_units.alive_simulated_cpu_ids, g_units.simulated_count, cpu_id);
        }
        pushUnitCpuId(cpu_id);
    }

    uint32_t UnitArray::findBuildingAt(TileCoord coord)
    {
        std::span building_ids = {begin(alive_building_cpu_ids),
                                  begin(alive_building_cpu_ids) + buildings_count};

        auto it =
            std::find_if(begin(building_ids), end(building_ids), [=, this](uint32_t cpu_id)
                         { return buildings.at(cpu_id).grid_pos == coord; });
        if (it == end(building_ids))
        {
            return NULL_AGENT_ID;
        }
        return *it;
    }

    void UnitArray::registerUnit(AgentId cpu_id)
    {
        const UnitCPU &unit = units.at(cpu_id);
        if (unit.isPlayer())
        {
            assert(player_count < alive_player_cpu_ids.size());
            alive_player_cpu_ids[player_count++] = cpu_id;
        }
        if (unit.isBuilding())
        {
            assert(buildings_count < alive_building_cpu_ids.size());
            alive_building_cpu_ids[buildings_count++] = cpu_id;
        }
        if (unit.isSimulated())
        {
            assert(simulated_count < alive_simulated_cpu_ids.size());
            alive_simulated_cpu_ids[simulated_count++] = cpu_id;
        }
    }

    void UnitArray::clear()
    {
        player_count = 0u;
        buildings_count = 0u;
        simulated_count = 0u;
        max_count = 0u;
        freelist_head = NULL_UNIT_ID;
    }

} // namespace agents