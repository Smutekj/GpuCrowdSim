#pragma once

#include <array>
#include <string_view>

#include <better-enums/enum.h>

#include <Vector2.h>
#include <Color.h>
#include <Buffer.h>
#include <Utils/TimerQuery.h>

#include "../Resources/Shaders/enemies/commonBindings.h"
#include "../Resources/Shaders/enemies/commonCombat.h"
#include "Settings.h"
#include "Chunk.h"
#include "Camera3D.h"
#include "Agent.h"
#include "GPUBridge.h"
#include "Utils/Statistics.h"

class GameWorld;
class Renderer;
class Assets;
class LayersHolder;

using AgentId = uint32_t;
using TeamId = uint32_t;
static inline constexpr TeamId PLAYER_TEAM_ID = 0u;

namespace agents
{
    constexpr std::array SHADER_IDS = {
        (const char *)"ScatterCellIds",
        "WriteCommandRadix",
        "RadixSortCount",
        "RadixSortScan",
        "RadixSortScatter",
        "CountingSortSortGrid",
        "CountingSortWriteCommandGrid",
        "ExtractSimulationData",
        "FillAgentCollisionGrid",
        "SimulateAgents",
        "SimulateAgentsForce",
        "SimulateAgentsSolver",
        "SimulateAgentsIntegrate",
        "ReturnSimulationData",
        "UpdateAgentsSimple",
        "DrawSwarmAgents",

        "ClearAgentModifiers",
        "ApplyAgentModifiers",
        "ApplyHealthModifiers",

        "CountingSortCount",
        "CountingSortWriteCommand",
        "Prescan",
        "PrescanCollect",
        "CountingSortSort",

        "CountingSortCountGeneral",
        "CountingSortWriteCommandGeneral",
        "CountingSortSortGeneral",

        "RadixSortCountInds",
        "RadixSortScanInds",
        "RadixSortScatterInds",

        "ZeroGrid",
        "ZeroCombatGrid",

        "WriteCommand",
        "DistributeOnGrid",
        "FindTarget",
        "KillAgents",
        "KillSimulatedAgents",
        "KillAllEnemies",
        "SpawnAgents",
        "InitFreelist",

        "WriteCommandLights",
        "UpdateLights",
        "SpawnLights",

        "WriteCommandProjectiles",
        "UpdateProjectiles",
        "SpawnProjectiles",

        "WriteCommandTowers",
        "UpdateTowers",
        "DrawTowers",
        "AnimateTowersUI",
        "KillTowers",
        "SpawnTowers",

        "WriteCommandWeapons",

        "WriteCommandAreaEffects",
        "SpawnAreaEffect",
        "UpdateAreaEffect",

        "UpdateChain",

        "WriteCommandBeams",
        "UpdateBeam",

        "WriteCommandSpawners",
        "UpdateSpawnerAgentLinks",
        "UpdateSpawners",
        "ActivateSpawners",
        "SpawnSpawners",

        "WriteCommandSprites",
        "UpdateSprite",

        "WriteCommandStatusEffects",
        "FilterNewStatusEffects",
        "SpawnStatusEffects",
        "ResetStatusEffectList",
        "UpdateStatusEffect",
        "ConstructStatusEffectList",

        "WriteCommandUnits",
        "UpdateUnits",
        "DrawUnits",
        "KillUnits",
        "SpawnUnits",
        "DrawSelectedUnit",
        "EraseUnits",

        "DrawTowerModel",
        "DrawUnitHealthBar",
        "DrawTowerHealthBar",
        "DrawGunTower",
        "DrawShape",
        "DrawRoundedRect",
        "DrawGunTank",
        "DrawBlob",
        "DrawTriangle",
        "DrawTargetLine",
        "DrawProjectile",
        "DrawAreaEffect",
        "DrawLight",
        "DrawSprite",
        "DrawBeam",

        "DrawAgentsOnMinimap",
        "DrawMapOnMinimap",
        "DrawViewOnMinimap",
    };
    template <size_t N>
    struct FixedString
    {
        char data[N]{};
        consteval FixedString(const char (&s)[N]) { std::copy_n(s, N, data); }
        constexpr operator std::string_view() const { return {data, N - 1}; }
    };

}

template <class DataType, std::size_t MAX_INDEX_VALUE, std::size_t ALIGNEMENT = 16>
struct StaticStack
{
    template <
        class T,
        class = std::enable_if_t<std::is_same_v<std::decay_t<T>, DataType>>>
    bool push(T &&datum)
    {
        if (m_count >= MAX_INDEX_VALUE)
        {
            return false;
        }
        m_data[m_count] = std::forward<T>(datum);
        m_count++;
        return true;
    }

    void clear()
    {
        m_count = 0;
    }

    DataType *data()
    {
        return m_data.data();
    }

    std::size_t dataSize() const
    {
        return m_count * sizeof(DataType);
    }

    uint32_t count() const
    {
        return m_count;
    }

private:
    alignas(ALIGNEMENT) uint32_t m_count = 0;
    std::array<DataType, MAX_INDEX_VALUE> m_data;
};

struct EntityGPU
{
    alignas(8) Vec2 pos;
    alignas(8) Vec2 vel;
    alignas(8) Vec2 scale;
    alignas(8) Vec2 orient;

    uint32_t generation;
    uint32_t next_list_id;
};

struct SpriteGPU
{
    alignas(16) Color color;
    alignas(8) Vec2 pos;
    alignas(8) Vec2 scale;
    alignas(8) Vec2 orient;

    uint32_t entity_id;
    uint32_t sprite_id;

    float time;
    uint32_t data2;
};

struct BeamVertexAttribute
{
    alignas(16) Color color;
    alignas(16) Color outline_color;
    Vec2 start_pos;
    Vec2 end_pos;

    float width;
    float outline_width;
    float time;
    float data;
};

struct ShapeVertexAttributes
{
    alignas(16) Color color;
    Color outline_color;
    Vec2 pos;
    Vec2 scale;
    Vec2 scale2;
    float angle;
    float corner_radius;
    float outline_width;
    float smooth_factor;
    uint32_t value1;
    uint32_t value2;
    uint32_t shape_type;
    uint32_t depth;
};

struct BlobVertexAttributes
{
    alignas(16) Color color;
    alignas(16) Color outline_color;
    Vec2 pos;
    float radius;
    float angle;

    uint32_t status;
    uint32_t motion_state;
    float outline_width;
    float time;
};

struct TriVertexAttributes
{
    alignas(16) Color color;
    alignas(16) Color outline_color;
    Vec2 world_pos;
    Vec2 scale;
    float radius;

    float angle;
    uint32_t status;
    float outline_width;
    float time;
};

struct RoundedRectVertexAttributes
{
    alignas(16) Color color;
    Color outline_color;
    Vec2 pos;
    Vec2 scale;
    float angle;
    float corner_radius;
    float outline_width;
    float smooth_factor;
};
struct GunTowerVertexAttributes
{
    alignas(16) Color color;
    alignas(16) Color outline_color;

    Vec2 world_pos;
    Vec2 scale;

    float angle;
    float radius;

    uint32_t status;
    uint32_t level;
    float outline_width;

    uint32_t prev_anim_state_pair;
    float prev_time;
    uint32_t anim_state_pair;
    float time;
};
struct GunTankVertexAttributes
{
    alignas(16) Color color;
    Color outline_color;

    Vec2 world_pos;
    Vec2 scale;

    float head_angle;
    float body_angle;
    float radius;

    uint32_t status;
    uint32_t level;
    float outline_width;

    uint32_t prev_anim_state_pair;
    float prev_time;
    uint32_t anim_state_pair;
    float time;
};

constexpr uint32_t bitfieldExtract(uint32_t value, uint32_t offset, uint32_t bits)
{
    const uint32_t mask = (bits >= 32) ? 0xFFFFFFFFu : ((1u << bits) - 1u);
    return (value >> offset) & mask;
}
constexpr uint32_t bitfieldInsert(uint32_t base, uint32_t insert, uint32_t offset, uint32_t bits)
{
    const uint32_t mask = ((bits >= 32) ? 0xFFFFFFFFu : ((1u << bits) - 1u)) << offset;
    return (base & ~mask) | ((insert << offset) & mask);
}
inline uint16_t packUnorm16(float v)
{
    v = std::clamp(v, 0.0f, 1.0f);
    return static_cast<uint16_t>(std::lround(v * 65535.0f));
}
inline float unpackUnorm16(uint16_t v)
{
    return static_cast<float>(v) / 65535.0f;
}
inline uint32_t packUnorm2x16(float x, float y)
{
    return static_cast<uint32_t>(packUnorm16(x)) |
           (static_cast<uint32_t>(packUnorm16(y)) << 16);
}
inline void unpackUnorm2x16(uint32_t packed, float &x, float &y)
{
    x = unpackUnorm16(static_cast<uint16_t>(packed & 0xFFFFu));
    y = unpackUnorm16(static_cast<uint16_t>(packed >> 16));
}
inline float glslMod(float x, float y)
{
    return x - y * std::floor(x / y);
}

enum class EnemyType : uint32_t
{
    ExploBlob = 0u,
    Shooter,
    Commander,
    Fatty,
    Speeder,
};

struct AgentGPU
{
    AgentGPU();

    alignas(8) Vec2 pos;
    alignas(8) Vec2 vel;

    uint32_t speed_max_speed;
    float health;
    float action_time;
    uint32_t status;

    uint32_t radius_angle;

    uint32_t target_id;

    uint32_t generation_team_id_type_inv_mass;

    float max_health;

    uint32_t attack_speed_damage;
    uint32_t range_armor;

    uint32_t goal_id;
    uint32_t next_list_item;
};
constexpr int WTF = sizeof(AgentGPU);
inline void setTeamId(AgentGPU &agent, uint32_t team_id)
{
    agent.generation_team_id_type_inv_mass =
        bitfieldInsert(agent.generation_team_id_type_inv_mass, team_id,
                       AGENT_TEAM_ID_BIT_OFFSET, AGENT_TEAM_ID_BIT_COUNT);
}
inline void setStatusBit(AgentGPU &agent, uint32_t bit_offset)
{
    agent.status = bitfieldInsert(agent.status, 1u, bit_offset, 1u);
}
inline void setStatusBit(uint32_t &status, uint32_t bit_offset)
{
    status = bitfieldInsert(status, 1u, bit_offset, 1u);
}
inline void unsetStatusBit(uint32_t &status, uint32_t bit_offset)
{
    status &= (~(1u << bit_offset));
}
inline void setMotionState(AgentGPU &agent, uint32_t state_id)
{
    agent.status = bitfieldInsert(agent.status, state_id, MOTION_STATE_BIT_OFFSET, MOTION_STATE_BIT_COUNT);
}

template <uint32_t... Bits>
constexpr uint32_t setStatusBits() noexcept
{
    static_assert(((Bits < 32) && ...), "bit offset out of range");
    uint32_t status = 0u;
    status |= ((uint32_t{1} << Bits) | ...);
    return status;
}
template <uint32_t... Bits>
constexpr uint32_t setStatusBits(uint32_t &status) noexcept
{
    static_assert(((Bits < 32) && ...), "bit offset out of range");
    status |= ((uint32_t{1} << Bits) | ...);
    return status;
}

inline float getRadius(const AgentGPU &agent)
{
    float r, a;
    unpackUnorm2x16(agent.radius_angle, r, a);
    return r * RADIUS_SCALE;
}
inline void setType(AgentGPU &agent, uint32_t type)
{
    agent.generation_team_id_type_inv_mass =
        bitfieldInsert(agent.generation_team_id_type_inv_mass, type,
                       AGENT_TYPE_BIT_OFFSET, AGENT_TYPE_BIT_COUNT);
}
inline void setInvMass(AgentGPU &agent, float inv_mass)
{
    uint32_t inv_mass_int = (uint32_t)(std::floor(inv_mass / INV_MASS_SCALE * ((float)(1 << AGENT_INV_MASS_BIT_COUNT) - 1.f)));
    agent.generation_team_id_type_inv_mass =
        bitfieldInsert(agent.generation_team_id_type_inv_mass, inv_mass_int,
                       AGENT_INV_MASS_BIT_OFFSET, AGENT_INV_MASS_BIT_COUNT);
}
inline void setRadius(AgentGPU &agent, float radius)
{
    float r, a;
    unpackUnorm2x16(agent.radius_angle, r, a);
    agent.radius_angle = packUnorm2x16(radius / RADIUS_SCALE, a);
}
inline void setMaxSpeed(AgentGPU &agent, float max_speed)
{
    float sp, max_sp;
    unpackUnorm2x16(agent.speed_max_speed, sp, max_sp);
    agent.speed_max_speed = packUnorm2x16(sp, max_speed / MAX_SPEED_SCALE);
}

struct SimulationAgentGPU
{
    alignas(16) Vec2 pos;
    Vec2 vel;

    float radius;
    float speed;
    float inv_mass;
    uint32_t agent_index;
};

struct StatusEffectGPU
{
    float duration;
    float total_duration;

    uint32_t entity_id;        //! who the effect is applied to
    uint32_t applier_agent_id; //! who applied the effect

    uint32_t type; //! what the effect is
    uint32_t generation;

    float value1; //! contains necessary values to apply the effect
    float value2; //! contains necessary values to apply the effect
    uint32_t value3;
    uint32_t value4;
    uint32_t value5;

    uint32_t next_list_item;
};

struct AreaEffectGPU
{
    AreaEffectGPU();

    alignas(16) Vec2 pos;
    Vec2 scale;
    Vec2 radius_angle;

    float time;
    float lifetime;
    float damage;
    float instant_damage;

    uint32_t status;
    uint32_t type;
    uint32_t team_id;
    uint32_t entity_id;

    uint32_t applier_agent_id; //! who applied the effect
    float status_effect_duration;
    float status_effect_value1;
    float status_effect_value2;

    uint32_t padding1;
    uint32_t padding2;
};

struct ProjectileGPU
{
    alignas(8) Vec2 pos;
    alignas(8) Vec2 vel;

    uint32_t target_id;
    uint32_t shooter_agent_id;

    uint32_t status = 0u;
    uint32_t team_id = 0u;

    float damage = 10.f;
    float radius;
    uint32_t entity_id = NULL_AGENT_ID;
    float lifetime = 3.f;

    uint32_t type;
    uint32_t last_hit_agent_index;

    uint32_t value1;
    uint32_t value2;
    uint32_t value3;
    uint32_t value4;
};

struct TowerGPU
{
    alignas(8) TileCoord grid_size;
    TileCoord grid_pos;

    float turn_speed = 3.14f;
    float action_time = 0.f;
    uint32_t agent_id;
    uint32_t cpu_id;

    uint anim_state = 0;
    float anim_blend_time = 0.;
    float anim_state_time = 0.;
    float anim_offset = 0.;
    float anim_scale = 0.;
    float anim_offset_at_change = 0.;
    float anim_scale_at_change = 0.;

    uint32_t status = 0;
    uint32_t type = 0;
};

struct WeaponGPU
{
    WeaponGPU();

    uint32_t agent_id;
    uint32_t target_id;
    uint32_t cpu_id;

    float range;
    float attack_rate;
    float damage;

    float action_time;

    uint32_t type;
};

struct HealerGPU
{
    HealerGPU();

    Vec2 focus_center;

    uint32_t agent_id;
    uint32_t target_id;
    uint32_t cpu_id;

    float range;
    float heal_amount;

    float action_time;

    uint32_t type;
    uint32_t upgrade;
};

struct NewUnitGPU
{
    AgentGPU agent;
    UnitGpu unit;
    uint32_t cpu_id;
};

struct NewSpawnerAgentGPU
{
    uint32_t component_offset;
    uint32_t cpu_id;
    uint32_t component_count;
    uint32_t padding2;
};

struct LightGPU
{
    alignas(16) Color color = Color{10, 10, 10, 1};
    alignas(8) Vec2 pos;

    float radius;
    uint32_t entity_id;
};

struct BeamGPU
{
    alignas(16) Vec2 start_pos;
    Vec2 dir;

    float length;
    float width;
    float length_grow_speed;

    float damage;
    float burn_damage;

    float age;
    float lifetime;

    uint32_t team_id;
    uint32_t status;
    uint32_t type;
    uint32_t entity_id;
};

struct ChainLinkGPU
{
    alignas(16) Vec2 pos;
    Vec2 prev_pos;

    uint32_t agent_id;
    uint32_t prev_agent_id;

    uint32_t applier_agent_id;
    uint32_t status_type_team_id;

    float lifetime;
    float value1;
    uint32_t value2;
    uint32_t value3;
};

struct Timings
{
    Statistics stats;
    TimerQuery query;
};

namespace agents
{
    void init(Assets &assets, utils::Vector2u map_size);

    void preUpdate(float dt, Vec2 mouse_pos);
    void update(float dt, Vec2 mouse_pos);
    void postUpdate(float dt, Vec2 mouse_pos);

    void setView(const glm::mat4 &view_mat);
    void draw(Renderer &canvas, LayersHolder &layers, Assets &assets, const glm::mat4 &view_mat);
    void drawWorld(float dt);
    void drawSelection(const std::vector<AgentId> &selection, Renderer &canvas, const glm::mat4 &view_mat);
    void drawLights(const glm::mat4 &view_mat);

    void killAllEnemies();

    void insertProjectiles(const std::vector<ProjectileGPU> &projectiles);

    void setAgentPos(uint32_t entity_id, Vec2 pos, Vec2 vel, Vec2 orient);
    void setAgentTarget(uint32_t entity_id, uint32_t target_id);
    void insertAreaEffect(AreaEffectGPU effect);

    void countingSort(GlBuffer &vals_in, GlBuffer &vals_out);
    void countingSortGeneral(GlBuffer &vals_in, GlBuffer &vals_out,
                             uint32_t sorted_struct_size = 4,
                             uint32_t sorted_key_offset = 0,
                             uint32_t max_key = 1024u * 1024u / 4u);

    void recompileShaders();
    void simulateAgents(float dt);

    void parseEvents(GameWorld &world,
                     Vec2 view_center,
                     std::function<void(AgentId)> on_unit_erased,
                     std::function<void(EnemyType, Vec2)> on_swarm_agent_death);

    void insertEnemy(AgentGPU agent);
    AgentId insertTower(TowerGPU tower, AgentGPU agent);
    AgentId insertTower(TowerGPU tower, AgentGPU agent);
    AgentId insertUnit(AgentGPU agent, UnitGpu unit = {});
    void eraseUnits(std::vector<AgentId> cpu_ids);
    void insertSpawner(std::vector<SpawnerGPU> spawners, AgentGPU agent, TowerGPU tower, uint32_t cpu_id);

    void pushInstance(const ShapeVertexAttributes &instance_data);
    void drawShapes(const glm::mat4 view_mat, bool gpu_sorted = true);

    GLuint getMinimapTextureId();

    extern bool s_show_targets;
    extern bool g_draw_collision_grid;
    extern GlBuffer s_alive_in_ssbo;
    extern GlBuffer s_agents_array_ssbo;
    extern GlBuffer s_towers_alive_in_ssbo;
    extern GlBuffer s_indirect_dispatch_update_command_buffer;
    extern GlBuffer s_draw_shape_instances_buffer;
    extern std::size_t g_entity_count;
    extern float g_sun_intensity;
    extern float g_emissive;
    extern glm::vec3 g_ambient_color;
    extern glm::vec3 g_sun_color;
    extern glm::vec3 g_sun_pos;

    //! this is data I use to draw same things with animations as in the simulation but for UI
    //! ui_agents contain transformation data that the ui layout produces (changes every frame)
    //! ui_towers is simulated on GPU and we just supply agent_index and type at initialization  (changes on initalization)
    void drawUI(const glm::mat4 view_mat, const std::vector<AgentGPU> &ui_agents, Assets& assets, float dt);
    void initializeUITowers(const std::vector<TowerGPU> &ui_towers);

} //! namespace enemies

extern std::unordered_map<std::string, Timings> s_timings;
