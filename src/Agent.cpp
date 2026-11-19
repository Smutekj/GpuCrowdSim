#include "Agent.h"

#include <cassert>

#include "Chunk.h"
#include "PathfindingGPU.h"

namespace agents
{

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
          push_iterations(1)
    {
    }

    static uint32_t popUnitCpuId();
    static void pushUnitCpuId(uint32_t cpu_id);

    uint32_t insertTowerCPU(Vec2 pos, uint32_t type, float radius)
    {
        uint32_t new_cpu_id = popUnitCpuId();
        g_units.alive_tower_cpu_ids[g_units.towers_count] = new_cpu_id;
        g_units.towers_count++;

        g_units.gpu[new_cpu_id].pos = pos;
        g_units.gpu[new_cpu_id].vel = {0.f};
        g_units.gpu[new_cpu_id].focus_center = pos;
        g_units.gpu[new_cpu_id].radius = radius;
        g_units.gpu[new_cpu_id].status = 0;

        return new_cpu_id;
    }
    uint32_t insertUnitCPU(Vec2 pos, uint32_t type, float radius)
    {
        if (g_units.agents_count >= MAX_UNITS_COUNT)
        {
            return NULL_UNIT_ID;
        }

        uint32_t new_cpu_id = popUnitCpuId();
        g_units.alive_cpu_ids[g_units.agents_count] = new_cpu_id;
        g_units.agents_count++;

        g_units.units[new_cpu_id].pos = pos;
        g_units.units[new_cpu_id].radius = radius;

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
            new_unit_id = g_units.freelist_head;
            g_units.freelist_head = g_units.units[g_units.freelist_head].status;
        }
        else
        {
            new_unit_id = g_units.max_count + 1;
            g_units.max_count++;
        }
        return new_unit_id;
    }

    void pushUnitCpuId(uint32_t cpu_id)
    {
        g_units.units[cpu_id].status = g_units.freelist_head;
        g_units.freelist_head = cpu_id;
    }

    void onUnitErasedOnGpu(uint32_t cpu_id)
    {
        assert(g_units.agents_count > 0);

        pushUnitCpuId(cpu_id);

        auto it = std::find(begin(g_units.alive_cpu_ids), begin(g_units.alive_cpu_ids) + g_units.agents_count, cpu_id);
        std::size_t removed_pos = it - begin(g_units.alive_cpu_ids);
        assert(it != begin(g_units.alive_cpu_ids) + g_units.agents_count);

        g_units.agents_count--;
        g_units.alive_cpu_ids[removed_pos] = g_units.alive_cpu_ids[g_units.agents_count];
    }
    void onTowerErasedOnGpu(uint32_t cpu_id)
    {
        assert(g_units.towers_count > 0);

        TileCoord grid_pos = g_units.buildings.at(cpu_id).grid_pos;
        TileCoord grid_size = g_units.buildings.at(cpu_id).grid_size;
        for (uint32_t diy = 0; diy < grid_size.y; ++diy)
        {
            for (uint32_t dix = 0; dix < grid_size.x; ++dix)
            {
                TileCoord coord = grid_pos + TileCoord{dix, diy};
                if(g_map.tileAt(coord).type == TileType::Building)
                {
                    g_map.setTileAt(coord, Tile{TileType::None, TileDir::Center});
                    g_map.tileAt(coord).navigable = 0u;
                }
            }
        }
        if (g_units.buildings.at(cpu_id).type == TOWER_TYPE_LIGHT || g_units.buildings.at(cpu_id).type == TOWER_TYPE_MAIN_BUILDING)
        {
            pathfinding::eraseFlowfieldTarget(grid_pos, 0);
        }

        pushUnitCpuId(cpu_id);

        auto it = std::find(begin(g_units.alive_tower_cpu_ids), begin(g_units.alive_tower_cpu_ids) + g_units.towers_count, cpu_id);
        std::size_t removed_pos = it - begin(g_units.alive_tower_cpu_ids);
        assert(it != begin(g_units.alive_tower_cpu_ids) + g_units.towers_count);

        g_units.towers_count--;
        g_units.alive_tower_cpu_ids[removed_pos] = g_units.alive_tower_cpu_ids[g_units.towers_count];
    }

    uint32_t UnitArray::findBuildingAt(TileCoord coord)
    {
        std::span building_ids = {begin(alive_tower_cpu_ids),
                                  begin(alive_tower_cpu_ids) + towers_count};

        auto it =
            std::find_if(begin(building_ids), end(building_ids), [=, this](uint32_t cpu_id)
                         { return buildings.at(cpu_id).grid_pos == coord; });
        if (it == end(building_ids))
        {
            return NULL_AGENT_ID;
        }
        return *it;
    }
    
    
        void UnitArray::clear()
        {
            g_units.agents_count = 0u;
            g_units.towers_count = 0u;
            g_units.max_count = 0u;
            g_units.freelist_head = 0u;
        }
} // namespace agents