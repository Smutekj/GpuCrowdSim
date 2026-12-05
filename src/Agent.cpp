#include "Agent.h"

#include <algorithm>
#include <cassert>

#include "Chunk.h"
#include "PathfindingGPU.h"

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
    std::array<AgentBase, AGENT_TYPES_MAX_COUNT> g_agent_bases;
    UnitArray g_units;
    EnemySimulationProperties s_simulation_properties;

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