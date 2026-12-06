#include "EnemySystemGPU.h"

#include <span>
#include <unordered_set>

#include <nvtx3/nvtx3.hpp>

#include <Renderer.h>
#include <FrameBuffer.h>
#include <Shader.h>
#include <Rectangle.h>
#include <BlurredRect.h>
#include <ViewMatrix.h>
#include <Utils/Logging.h>
#include <Buffer.h>
#include <DrawLayer.h>

#include "Utils/Time.h"
#include "Utils/TimingsTree.h"
#include "Utils/StaticStack.h"
#include "Camera3D.h"
#include "GameWorld.h"
#include "Assets.h"
#include "MapRenderer.h"
#include "serializers.h"
#include "Utils/RandomTools.h"
#include "PathfindingGPU.h"
#include "ParticleSystemGPU.h"
#include "SoundSystem.h"
#include "../Resources/Shaders/map/commonBindings.h"
#include "../Resources/Shaders/enemies/commonBindings.h"
#include "../Resources/Shaders/pathfinding/commonBindings.h"
#include "../Resources/Shaders/particles/commonBindings.h"
#include "../Resources/Shaders/enemies/commonCombat.h"
#include "Utils/GpuUtils.h"

using namespace gpu_utils;

#define ORDER_BY_GRID 1
#define SORTED_IDS 1

#define PARENS ()

#define EXPAND(...) EXPAND4(EXPAND4(EXPAND4(EXPAND4(__VA_ARGS__))))
#define EXPAND4(...) EXPAND3(EXPAND3(EXPAND3(EXPAND3(__VA_ARGS__))))
#define EXPAND3(...) EXPAND2(EXPAND2(EXPAND2(EXPAND2(__VA_ARGS__))))
#define EXPAND2(...) EXPAND1(EXPAND1(EXPAND1(EXPAND1(__VA_ARGS__))))
#define EXPAND1(...) __VA_ARGS__

#define FOR_EACH(macro, ...) \
    __VA_OPT__(EXPAND(FOR_EACH_HELPER(macro, __VA_ARGS__)))
#define FOR_EACH_HELPER(macro, a1, ...) \
    macro(a1)                           \
        __VA_OPT__(FOR_EACH_AGAIN PARENS(macro, __VA_ARGS__))
#define FOR_EACH_AGAIN() FOR_EACH_HELPER

#define STRINGIFY2(X) #X
#define STRINGIFYA(X) STRINGIFY2(X)

#define CREATE_STAGE(phase, stage_name)                                           \
    PUSH_DEBUG_LITERAL_GL(0, STRINGIFYA(phase) "-Update " STRINGIFYA(stage_name)) \
    phase##update##stage_name(dt);                                                \
    POP_DEBUG_GL()

#define PREUPDATE_STAGE(stage_name) CREATE_STAGE(pre, stage_name)
#define UPDATE_STAGE(stage_name) CREATE_STAGE(, stage_name)
#define POSTUPDATE_STAGE(stage_name) CREATE_STAGE(post, stage_name)
#define SWAP_BUFFERS(buffer_name) swapBuffers(s_##buffer_name##_alive_in_ssbo, s_##buffer_name##_alive_out_ssbo)

#define LABEL_BUFFER(buffer_name) \
    glObjectLabel(GL_BUFFER, buffer_name.getHandle(), sizeof(STRINGIFY2(buffer_name)), STRINGIFY2(buffer_name));
#define LABEL_AND_ZERO_BUFFER(buffer_name)                                                                       \
    glObjectLabel(GL_BUFFER, buffer_name.getHandle(), sizeof(STRINGIFY2(buffer_name)), STRINGIFY2(buffer_name)); \
    glClearNamedBufferData(buffer_name.getHandle(), GL_R8UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, &ZERO);

#define MAKE_INSTANCED_DRAW_CALL(instance_name, ShaderName)                                                       \
    glCopyNamedBufferSubData(s_##instance_name##_instances_buffer.getHandle(),                                    \
                             s_indirect_draw_command_buffer.getHandle(),                                          \
                             0,                                                                                   \
                             HEALERS_DRAW_DISPATCH_BUFFER_OFFSET + offsetof(DrawDispatchCommand, instance_count), \
                             4);                                                                                  \
    glMemoryBarrier(GL_COMMAND_BARRIER_BIT);                                                                      \
    s_sprite_atlas_ubo.bind(TOWERS_TILE_ATLAS_UNIFORM_BINDING);                                                   \
    assets.atlases.getTexture(TextureId::GameThings).bind();                                                      \
    s_shaders.getShader(index_of<STRINGIFY(ShaderName)>()).setUniform("u_time", (float)g_time);                   \
    s_shaders.getShader(index_of<STRINGIFY(ShaderName)>()).setUniform("u_view_projection", view_mat);             \
    s_shaders.getShader(index_of<STRINGIFY(ShaderName)>()).use();                                                 \
    s_##instance_name##s_vertex_array.bind();                                                                     \
    glDrawArraysIndirect(GL_TRIANGLES, (void *)HEALERS_DRAW_DISPATCH_BUFFER_OFFSET);                              \
    s_##instance_name##_instances_buffer.setData(4, &ZERO, 0);

#define MAKE_ATTRIBUTE(Type) makeAttribute<Type>(),

#define MAKE_INSTANCED_VERTEX_ARRAY2(instance_name, TypeName, max_instances_count, ...)                               \
    s_##instance_name##_instances_buffer.initialize(GlBufferType::SSBO, 16 + max_instances_count * sizeof(TypeName)); \
    VAOId instance_name##s_layout;                                                                                    \
    instance_name##s_layout.vertex_attirbutes = {makeAttribute<Vec2>(), makeAttribute<Vec2>()};                       \
    instance_name##s_layout.vertex_size = 2 * sizeof(Vec2);                                                           \
    instance_name##s_layout.instanced_attributes = {                                                                  \
        FOR_EACH(MAKE_ATTRIBUTE, __VA_ARGS__)};                                                                       \
    instance_name##s_layout.instance_size = sizeof(TypeName);                                                         \
    s_##instance_name##s_vertex_array.init(instance_name##s_layout, 0, s_particles_vbo, 16, s_##instance_name##_instances_buffer.getHandle());

#define MAKE_INSTANCED_VERTEX_ARRAY(instance_name, TypeName, ...) \
    MAKE_INSTANCED_VERTEX_ARRAY2(instance_name, TypeName, MAX_SPRITE_COMPS_COUNT, __VA_ARGS__)

//! GENERATES OFFSET VALUES INTO DISPATCH COMMAND BUFFER
#define X(buffer_name) constexpr GLintptr buffer_name##_OFFSET = buffer_name##_ID * sizeof(ComputeDispatchCommand);
COMMAND_BUFFER_X_LIST(X)
#undef X

constexpr GLintptr AGENTS_DRAW_DISPATCH_BUFFER_OFFSET = AGENTS_DRAW_DISPATCH_BUFFER_ID * sizeof(DrawDispatchCommand);
constexpr GLintptr PROJECTILES_DRAW_DISPATCH_BUFFER_OFFSET = PROJECTILES_DRAW_DISPATCH_BUFFER_ID * sizeof(DrawDispatchCommand);
constexpr GLintptr TOWERS_DRAW_DISPATCH_BUFFER_OFFSET = TOWERS_DRAW_DISPATCH_BUFFER_ID * sizeof(DrawDispatchCommand);
constexpr GLintptr HEALERS_DRAW_DISPATCH_BUFFER_OFFSET = HEALERS_DRAW_DISPATCH_BUFFER_ID * sizeof(DrawDispatchCommand);
constexpr GLintptr SPRITES_DRAW_DISPATCH_BUFFER_OFFSET = SPRITES_DRAW_DISPATCH_BUFFER_ID * sizeof(DrawDispatchCommand);
constexpr GLintptr AREA_EFFECTS_DRAW_DISPATCH_BUFFER_OFFSET = AREA_EFFECTS_DRAW_DISPATCH_BUFFER_ID * sizeof(DrawDispatchCommand);
constexpr GLintptr LIGHTS_DRAW_DISPATCH_BUFFER_OFFSET = LIGHTS_DRAW_DISPATCH_BUFFER_ID * sizeof(DrawDispatchCommand);

struct ProjectilesDataGPU
{
    uint32_t agent_freelist_head = NULL_PROJECTILE_ID;
    uint32_t agents_count = 0;
    uint32_t max_agents_count = 0;
    uint32_t padding1;
    std::array<ProjectileGPU, MAX_PROJECTILES_COUNT> projectiles;
};

static inline constexpr int MAX_GPU_AGENTS_COUNT = MAX_AGENTS_COUNT;
static inline constexpr int NULL_AGENT_ID_GPU = 0;
struct AgentsDataGPU
{
    uint32_t agent_freelist_head = NULL_AGENT_ID;
    uint32_t agents_count = 0;
    uint32_t max_agents_count = 0;
    uint32_t padding1;
    std::array<AgentGPU, MAX_GPU_AGENTS_COUNT> agents;
};
struct AgentDeathGPU
{
    alignas(8) Vec2 nav_pos;
    uint32_t reason;
    uint32_t killer_cpu_id;
    uint32_t killer_agent_id;
    uint32_t base_motion_state;
};
using AgentDeathsBufferGPU = std::array<AgentDeathGPU, MAX_GPU_AGENTS_COUNT>;

struct AgentModifiersGPU
{
    uint32_t status;
    uint32_t killer_agent_id;

    int speed;
    int speed_log;
    int attack_speed_log;
    int range;
    int armor;
    int damage_log;

    uint32_t damage_received;
    uint32_t health_healed;

    uint32_t status_effects_list_head;
    float padding;

    uint32_t force;
    uint32_t team_id;
};
using AgentModifiersBufferGPU = std::array<AgentModifiersGPU, MAX_GPU_AGENTS_COUNT>;

struct AgentBaseGPU
{
    float attack_speed;
    float damage;
    float health;
    float armor;
    float range;
    float speed;
    uint32_t armor_type;
    uint32_t damage_type;
};
using AgentBasesBufferGPU = std::array<AgentBaseGPU, MAX_GPU_AGENTS_COUNT>;

struct NewAreaEffectsGPU
{
    uint count = 0;
    uint padding1;
    uint padding2;
    uint padding3;

    std::array<AreaEffectGPU, 1000> area_effects;
};
static NewAreaEffectsGPU s_new_area_effects;

struct NewRadialAreaEffectsGPU
{
    uint32_t count = 0;
    uint32_t padding1;
    uint32_t padding2;
    uint32_t padding3;

    std::array<RadialAreaEffect, 1000> area_effects;
};
static NewRadialAreaEffectsGPU s_new_radial_area_effects;

//! array that we stream to GPU each frame that contains new agent data
struct NewAgentsGPU
{
    alignas(8) uint32_t count;
    uint32_t padding1;
    uint32_t padding2;
    uint32_t padding3;
    std::array<AgentGPU, MAX_GPU_AGENTS_COUNT> new_agents;
};
static NewAgentsGPU s_new_agents_gpu_data;

struct NewTowersGPU
{
    alignas(8) uint32_t count;
    uint32_t padding1;
    uint32_t padding2;
    uint32_t padding3;
    struct NewTowerData
    {
        AgentGPU entity;
        TowerGPU component;
        uint32_t cpu_id;
    };
    std::array<NewTowerData, MAX_TOWERS_COUNT> new_towers;
};
static NewTowersGPU s_new_towers_gpu_data;

struct NewUnitsGPU
{
    alignas(8) uint32_t count;
    uint32_t padding1;
    uint32_t padding2;
    uint32_t padding3;

    std::array<NewUnitGPU, MAX_UNITS_COUNT> new_units;
};
static NewUnitsGPU s_new_units_gpu_data;

struct NewSpawnersGPU
{
    alignas(8) uint32_t count;
    uint32_t padding1;
    uint32_t padding2;
    uint32_t padding3;

    std::array<SpawnerGPU, MAX_TOWERS_COUNT> new_spawners;
};
static NewSpawnersGPU s_new_spawners_components_gpu_data;
static uint32_t s_new_spawners_agent_gpu_data_count = 0;
static std::array<NewSpawnerAgentGPU, 1000> s_new_spawners_agent_gpu_data;

struct NewProjectilesGPU
{
    alignas(8) uint32_t count = 0;
    //! I do not know why there is padding :(
    uint32_t padding1;
    uint32_t padding2;
    uint32_t padding3;
    std::array<ProjectileGPU, MAX_PROJECTILES_COUNT> new_projectiles;
};
static NewProjectilesGPU s_new_projectiles_gpu_data;

struct GridDimensionsGPU
{
    alignas(16) utils::Vector2u grid_size;
    float grid_dim;
    uint32_t padding1;
};

struct MapGridDimensionsGPU
{
    alignas(16) utils::Vector2u map_size;

    int chunks_in_map_count;
    int chunk_size;

    float tile_dim;
    int padding1;

    int padding2;
    int padding3;
};

AgentGPU::AgentGPU()
    : pos({0.f}),
      vel({0.f}),
      radius_angle(0),
      target_id(NULL_AGENT_ID),
      generation_team_id_type_inv_mass(0),
      speed_max_speed(0),
      status(0),
      health(100.f),
      max_health(100.f),
      action_time(0.f),
      goal_id(0),
      next_list_item(NULL_AGENT_ID)
{
    setRadius(*this, TILE_DIM / 4.f);
    setMaxSpeed(*this, 3.f * TILE_DIM);
}

WeaponGPU::WeaponGPU()
    : agent_id(NULL_AGENT_ID),
      target_id(NULL_AGENT_ID),
      range(TILE_DIM * 10.f),
      attack_rate(1.f),
      damage(20.f),
      action_time(0.f),
      type(0)
{
}
HealerGPU::HealerGPU()
    : focus_center({0.}),
      agent_id(NULL_AGENT_ID),
      target_id(NULL_AGENT_ID),
      cpu_id(NULL_AGENT_ID),
      range(TILE_DIM * 5.f),
      heal_amount(100.f),
      action_time(0.),
      type(0)
{
}

AreaEffectGPU::AreaEffectGPU()
    : pos({0.f}),
      scale({TILE_DIM}),
      scale_change_speed({0.f}),
      max_scale({TILE_DIM}),
      angle(0.f),
      lifetime(10.f),
      status(0),
      owner_agent_id(NULL_ENTITY_ID),
      applier{}
{
}

namespace agents
{
    constexpr uint32_t ZERO = 0;
    template <FixedString Id>
    consteval uint32_t index_of()
    {
        constexpr std::string_view sv = Id;
        static_assert(std::count(SHADER_IDS.begin(), SHADER_IDS.end(), sv) == 1,
                      "shader id missing or duplicated");
        return std::find(SHADER_IDS.begin(), SHADER_IDS.end(), sv) - SHADER_IDS.begin();
    }

    struct EventGPU
    {
        alignas(8) Vec2 pos;
        uint32_t type;
        uint32_t data1;

        uint32_t reason;
        uint32_t killer_cpu_id;
    };
    struct EventQueueGPU
    {
        uint32_t first;
        uint32_t last;
        uint32_t swarm_agents_alive_count;
        uint32_t padding2;
        std::array<EventGPU, MAX_EVENT_QUEUE_SIZE_GPU> events;
    };
    static GLsync s_readback_fence = nullptr;
    static uint32_t s_read_queue_index = 0;
    static uint32_t s_gpu_write_queue_index = 0;
    static uint32_t s_readback_write_queue_index = 0;
    static uint32_t s_pending_queue_readbacks = 0;
    constexpr uint32_t EVENT_QUEUE_COUNT = 3;
    struct EventQueueResources
    {
        GlBuffer queue_ssbo;
        GLuint staging_buffer_ssbo;
        EventQueueGPU *mapped_data;
        GLsync readback_fence = nullptr;
    };
    std::array<EventQueueResources, EVENT_QUEUE_COUNT> s_event_queue_resources;
    static GlBuffer s_unit_stats_ssbo;
    static GLuint s_unit_stats_staging_buffer = 0;
    static AgentStats *s_unit_stats_mapped_data = nullptr;
    static GLsync s_unit_stats_readback_fence = nullptr;
    static uint32_t s_unit_stats_readback_frame = 0;

    float g_sun_intensity = 0.7f;
    float g_emissive = 1.;
    glm::vec3 g_ambient_color = glm::vec3{0.3, 0.6, 0.6};
    glm::vec3 g_sun_color = glm::vec3{1.0, 1.0, 0.6};
    glm::vec3 g_sun_pos = glm::vec3{-10, -10, -20};

    GlBuffer s_prescan_in_ssbo;
    GlBuffer s_prescan_out_ssbo;
    GlBuffer s_counting_sort_ranks_ssbo;
    GlBuffer s_prescan_blocksum_in_ssbo;
    GlBuffer s_prescan_blocksum_out_ssbo;
    GlBuffer s_prescan_blocksum_garbage_ssbo;
    //! radix sort buffers for cell-ordering of agents
    GlBuffer s_keys_out_ssbo;
    GlBuffer s_keys_in_ssbo;
    GlBuffer s_vals_in_ssbo;
    GlBuffer s_inverted_vals_ssbo;
    GlBuffer s_vals_out_ssbo;
    GlBuffer s_hist_ssbo;
    GlBuffer s_agents_simulation_in_ssbo;
    GlBuffer s_agents_simulation_out_ssbo;
    GlBuffer s_agents_collision_grid_ssbo;
    //! agent_ids of all agents that participate in a physics simulation
    //! enemies + player controlled units, no buildings because
    //! they do not have velocity and have different shape
    static GlBuffer s_simulated_agents_alive_in_ssbo;
    static GlBuffer s_simulated_agents_alive_out_ssbo;

    static std::unique_ptr<FrameBuffer> s_minimap_pixels;

    GlBuffer s_heights_grid_ssbo;
    GlBuffer s_agents_array_ssbo;
    static GlBuffer s_agents_free_ids_ssbo;
    static GlBuffer s_agent_modifiers_ssbo;
    static GlBuffer s_agent_bases_ubo;
    static GlBuffer s_upgrades_ubo;
    GlBuffer s_agents_deaths_ssbo;

    static GlBuffer s_damage_events_ssbo;

    static GlBuffer s_search_grid_ssbo;
    static GlBuffer s_search_grid_results_ssbo;
    static GlBuffer s_projectiles_array_ssbo;
    static GlBuffer s_combat_grid_ssbo;
    GlBuffer s_alive_in_ssbo;
    static GlBuffer s_alive_out_ssbo;
    static GlBuffer s_swarm_agents_alive_in_ssbo;
    static GlBuffer s_swarm_agents_alive_out_ssbo;
    static GlBuffer s_new_agents_ssbo;
    static GlBuffer s_new_projectiles_ssbo;
    static GlBuffer s_alive_projectiles_in_ssbo;
    static GlBuffer s_alive_projectiles_out_ssbo;

    GlBuffer s_status_effects_array_ssbo;
    static GlBuffer s_status_effects_free_ids_ssbo;
    static GlBuffer s_new_status_effects_ssbo;
    static GlBuffer s_filtered_new_status_effects_ssbo;
    static GlBuffer s_status_effects_alive_in_ssbo;
    static GlBuffer s_status_effects_alive_out_ssbo;

    static GlBuffer s_new_area_effects_ssbo;
    static GlBuffer s_area_effects_alive_in_ssbo;
    static GlBuffer s_area_effects_alive_out_ssbo;
    static GlBuffer s_radial_area_effects_alive_in_ssbo;
    static GlBuffer s_radial_area_effects_alive_out_ssbo;

    static GlBuffer s_chains_alive_in_ssbo;
    static GlBuffer s_chains_alive_out_ssbo;

    static GlBuffer s_beams_alive_in_ssbo;
    static GlBuffer s_beams_alive_out_ssbo;
    static GlBuffer s_grid_colliders_ssbo;

    static GlBuffer s_new_spawners_ssbo;
    static GlBuffer s_spawners_array_ssbo;
    static GlBuffer s_spawners_alive_in_ssbo;
    static GlBuffer s_spawners_alive_out_ssbo;
    static GlBuffer s_spawner_agent_links_alive_in_ssbo;
    static GlBuffer s_spawner_agent_links_alive_out_ssbo;

    static GlBuffer s_new_lights_ssbo;
    static GlBuffer s_lights_array_ssbo;
    static GlBuffer s_lights_alive_in_ssbo;
    static GlBuffer s_lights_alive_out_ssbo;

    static GlBuffer s_new_towers_ssbo;
    GlBuffer s_towers_alive_in_ssbo;
    static GlBuffer s_towers_alive_out_ssbo;
    static GlBuffer s_alive_repairers_in_ssbo;
    static GlBuffer s_alive_repairers_out_ssbo;

    static GlBuffer s_units_array_ssbo;
    static GlBuffer s_unit_to_agents_ssbo;
    static GlBuffer s_units_alive_in_ssbo;
    static GlBuffer s_units_alive_out_ssbo;
    static GlBuffer s_new_units_ssbo;
    static GlBuffer s_selected_units_ssbo;

    static GlBuffer s_sprite_comps_array_ssbo;
    static GlBuffer s_sprite_comps_alive_in_ssbo;
    static GlBuffer s_sprite_comps_alive_out_ssbo;

    static GlBuffer s_sprite_instances_buffer;

    static glm::mat4 s_view_mat;
    static GlBuffer s_beam_instances_buffer;
    static VertexArrayObject s_beams_vertex_array;
    static GlBuffer s_blob_instances_buffer;
    static VertexArrayObject s_blobs_vertex_array;
    static GlBuffer s_tri_instances_buffer;
    static VertexArrayObject s_tris_vertex_array;
    static GlBuffer s_rounded_rect_instances_buffer;
    static VertexArrayObject s_rounded_rects_vertex_array;
    static GlBuffer s_gun_tower_instances_buffer;
    static VertexArrayObject s_gun_towers_vertex_array;
    static GlBuffer s_gun_tank_instances_buffer;
    static VertexArrayObject s_gun_tanks_vertex_array;

    constexpr std::size_t MAX_SHAPE_VERTEX_ATTRIBUTES_COUNT = 10000;
    static utils::StaticStack<ShapeVertexAttributes, MAX_SHAPE_VERTEX_ATTRIBUTES_COUNT> s_draw_shape_instances;

    static GlBuffer s_draw_shape_sorted_indices_buffer;
    GlBuffer s_draw_shape_instances_buffer;
    static VertexArrayObject s_draw_shapes_vertex_array;

    utils::StaticStack<ShapeAnimation, 200> s_animated_shapes;
    GlBuffer s_animated_shape_instances_buffer;
    static VertexArrayObject s_animated_shapes_vertex_array;

    static GlBuffer s_collision_grid_dimensions_ubo;
    static GlBuffer s_combat_grid_dimensions_ubo;
    static GlBuffer s_map_grid_dimensions_ubo;
    static GlBuffer s_sprite_atlas_ubo;
    static GlBuffer s_new_spawner_agent_ubo;

    static GLuint s_particles_vao;
    static GLuint s_particles_vbo;
    static bool s_initialized = false;

    static GlBuffer s_indirect_draw_command_buffer;
    GlBuffer s_indirect_dispatch_update_command_buffer;
    constexpr uint32_t COLLISION_CELLS_PER_MAP_CELL = 2;
    constexpr float COLLISION_GRID_DIM = TILE_DIM / COLLISION_CELLS_PER_MAP_CELL;
    static utils::Vector2u s_collision_grid_size = {512};

    constexpr uint32_t MAP_CELLS_PER_COMBAT_CELL = 2;
    static utils::Vector2u s_combat_grid_size = {128};
    constexpr float COMBAT_GRID_DIM = TILE_DIM * MAP_CELLS_PER_COMBAT_CELL;
    struct CombatGridCellGPU
    {
        uint32_t counts[MAX_TEAMS_COUNT];
        uint32_t heads[MAX_TEAMS_COUNT];
    };
    struct SearchCriteria
    {
        uint32_t min_health;
        uint32_t max_health;
        uint32_t min_progress;
        uint32_t max_progress;
    };
    struct SearchGridCellGPU
    {
        SearchCriteria criteria[MAX_TEAMS_COUNT];
    };

    static ShaderProgramHolder s_shaders = ShaderProgramHolder(
        {
            std::filesystem::path{RESOURCES_DIR} / "Shaders/",
            std::filesystem::path{RESOURCES_DIR} / "Shaders/enemies/",
            std::filesystem::path{RESOURCES_DIR} / "Shaders/lygia/",
        });
    struct TowerDispatch
    {
        ShaderProgram *p_update_shader = nullptr;
        ShaderProgram *p_draw_shader = nullptr;
        uint32_t tower_type;
        uint32_t dispatch_offset;
    };

    double g_time = 0.f;
    bool g_show_targets = false;
    bool g_draw_collision_grid = false;
    bool g_draw_minimap = false;
    std::size_t g_entity_count = 0;
    std::array<AgentStats, AGENT_TYPES_COUNT> g_agent_stats{};

    static void loadShaders();
    static void initRadixSort();

    void deinit()
    {
        for (auto &resources : s_event_queue_resources)
        {
            if (resources.readback_fence)
            {
                glDeleteSync(resources.readback_fence);
                resources.readback_fence = nullptr;
            }
            if (resources.staging_buffer_ssbo != 0)
            {
                if (resources.mapped_data)
                {
                    glBindBuffer(GL_SHADER_STORAGE_BUFFER, resources.staging_buffer_ssbo);
                    glUnmapBuffer(GL_SHADER_STORAGE_BUFFER);
                    glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
                    resources.mapped_data = nullptr;
                }
                glDeleteBuffers(1, &resources.staging_buffer_ssbo);
                resources.staging_buffer_ssbo = 0;
            }
            resources.queue_ssbo.release();
        }
        if (s_unit_stats_readback_fence)
        {
            glDeleteSync(s_unit_stats_readback_fence);
            s_unit_stats_readback_fence = nullptr;
        }
        if (s_unit_stats_staging_buffer != 0)
        {
            if (s_unit_stats_mapped_data)
            {
                glBindBuffer(GL_SHADER_STORAGE_BUFFER, s_unit_stats_staging_buffer);
                glUnmapBuffer(GL_SHADER_STORAGE_BUFFER);
                glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
                s_unit_stats_mapped_data = nullptr;
            }
            glDeleteBuffers(1, &s_unit_stats_staging_buffer);
            s_unit_stats_staging_buffer = 0;
        }
        s_unit_stats_ssbo.release();
        if (s_readback_fence)
        {
            glDeleteSync(s_readback_fence);
            s_readback_fence = nullptr;
        }

        s_minimap_pixels.reset();
        if (s_particles_vbo != 0)
        {
            glDeleteBuffers(1, &s_particles_vbo);
            s_particles_vbo = 0;
        }
        if (s_particles_vao != 0)
        {
            glDeleteVertexArrays(1, &s_particles_vao);
            s_particles_vao = 0;
        }

#define RELEASE_BUFFER(buffer_name) buffer_name.release();
        RELEASE_BUFFER(s_prescan_in_ssbo);
        RELEASE_BUFFER(s_prescan_out_ssbo);
        RELEASE_BUFFER(s_counting_sort_ranks_ssbo);
        RELEASE_BUFFER(s_prescan_blocksum_in_ssbo);
        RELEASE_BUFFER(s_prescan_blocksum_out_ssbo);
        RELEASE_BUFFER(s_prescan_blocksum_garbage_ssbo);
        RELEASE_BUFFER(s_keys_out_ssbo);
        RELEASE_BUFFER(s_keys_in_ssbo);
        RELEASE_BUFFER(s_vals_in_ssbo);
        RELEASE_BUFFER(s_inverted_vals_ssbo);
        RELEASE_BUFFER(s_vals_out_ssbo);
        RELEASE_BUFFER(s_hist_ssbo);
        RELEASE_BUFFER(s_agents_simulation_in_ssbo);
        RELEASE_BUFFER(s_agents_simulation_out_ssbo);
        RELEASE_BUFFER(s_simulated_agents_alive_in_ssbo);
        RELEASE_BUFFER(s_simulated_agents_alive_out_ssbo);
        RELEASE_BUFFER(s_heights_grid_ssbo);
        RELEASE_BUFFER(s_agents_array_ssbo);
        RELEASE_BUFFER(s_agents_free_ids_ssbo);
        RELEASE_BUFFER(s_agent_modifiers_ssbo);
        RELEASE_BUFFER(s_damage_events_ssbo);
        RELEASE_BUFFER(s_agent_bases_ubo);
        RELEASE_BUFFER(s_upgrades_ubo);
        RELEASE_BUFFER(s_agents_deaths_ssbo);
        RELEASE_BUFFER(s_projectiles_array_ssbo);
        RELEASE_BUFFER(s_combat_grid_ssbo);
        RELEASE_BUFFER(s_search_grid_ssbo);
        RELEASE_BUFFER(s_search_grid_results_ssbo);
        RELEASE_BUFFER(s_alive_in_ssbo);
        RELEASE_BUFFER(s_alive_out_ssbo);
        RELEASE_BUFFER(s_swarm_agents_alive_in_ssbo);
        RELEASE_BUFFER(s_swarm_agents_alive_out_ssbo);
        RELEASE_BUFFER(s_new_agents_ssbo);
        RELEASE_BUFFER(s_new_projectiles_ssbo);
        RELEASE_BUFFER(s_alive_projectiles_in_ssbo);
        RELEASE_BUFFER(s_alive_projectiles_out_ssbo);
        RELEASE_BUFFER(s_status_effects_array_ssbo);
        RELEASE_BUFFER(s_status_effects_free_ids_ssbo);
        RELEASE_BUFFER(s_new_status_effects_ssbo);
        RELEASE_BUFFER(s_filtered_new_status_effects_ssbo);
        RELEASE_BUFFER(s_status_effects_alive_in_ssbo);
        RELEASE_BUFFER(s_status_effects_alive_out_ssbo);
        RELEASE_BUFFER(s_new_area_effects_ssbo);
        RELEASE_BUFFER(s_area_effects_alive_in_ssbo);
        RELEASE_BUFFER(s_area_effects_alive_out_ssbo);
        RELEASE_BUFFER(s_radial_area_effects_alive_in_ssbo);
        RELEASE_BUFFER(s_radial_area_effects_alive_out_ssbo);
        RELEASE_BUFFER(s_chains_alive_in_ssbo);
        RELEASE_BUFFER(s_chains_alive_out_ssbo);
        RELEASE_BUFFER(s_beams_alive_in_ssbo);
        RELEASE_BUFFER(s_beams_alive_out_ssbo);
        RELEASE_BUFFER(s_grid_colliders_ssbo);
        RELEASE_BUFFER(s_new_spawners_ssbo);
        RELEASE_BUFFER(s_spawners_array_ssbo);
        RELEASE_BUFFER(s_spawners_alive_in_ssbo);
        RELEASE_BUFFER(s_spawners_alive_out_ssbo);
        RELEASE_BUFFER(s_spawner_agent_links_alive_in_ssbo);
        RELEASE_BUFFER(s_spawner_agent_links_alive_out_ssbo);
        RELEASE_BUFFER(s_new_lights_ssbo);
        RELEASE_BUFFER(s_lights_array_ssbo);
        RELEASE_BUFFER(s_lights_alive_in_ssbo);
        RELEASE_BUFFER(s_lights_alive_out_ssbo);
        RELEASE_BUFFER(s_new_towers_ssbo);
        RELEASE_BUFFER(s_towers_alive_in_ssbo);
        RELEASE_BUFFER(s_towers_alive_out_ssbo);
        RELEASE_BUFFER(s_alive_repairers_in_ssbo);
        RELEASE_BUFFER(s_alive_repairers_out_ssbo);
        RELEASE_BUFFER(s_units_array_ssbo);
        RELEASE_BUFFER(s_unit_to_agents_ssbo);
        RELEASE_BUFFER(s_units_alive_in_ssbo);
        RELEASE_BUFFER(s_units_alive_out_ssbo);
        RELEASE_BUFFER(s_new_units_ssbo);
        RELEASE_BUFFER(s_selected_units_ssbo);
        RELEASE_BUFFER(s_sprite_comps_array_ssbo);
        RELEASE_BUFFER(s_sprite_comps_alive_in_ssbo);
        RELEASE_BUFFER(s_sprite_comps_alive_out_ssbo);
        RELEASE_BUFFER(s_sprite_instances_buffer);
        RELEASE_BUFFER(s_indirect_draw_command_buffer);
        RELEASE_BUFFER(s_indirect_dispatch_update_command_buffer);
#undef RELEASE_BUFFER

        s_read_queue_index = 0;
        s_gpu_write_queue_index = 0;
        s_readback_write_queue_index = 0;
        s_pending_queue_readbacks = 0;
        s_initialized = false;
    }

    void onMapSizeChanged(utils::Vector2u map_size)
    {
        s_combat_grid_size = map_size / MAP_CELLS_PER_COMBAT_CELL;
        s_collision_grid_size = map_size * COLLISION_CELLS_PER_MAP_CELL;
        TextureOptions tex_opt;
        tex_opt.mipmap_levels = 0;
        tex_opt.wrap_x = TexWrapParam::Repeat;
        tex_opt.wrap_y = TexWrapParam::Repeat;

        s_minimap_pixels = std::make_unique<FrameBuffer>(2 * map_size.x, 2 * map_size.y, tex_opt);

        //! update grid dimensions
        GridDimensionsGPU combat_grid_dimensions = {
            .grid_size = s_combat_grid_size,
            .grid_dim = COMBAT_GRID_DIM};
        s_combat_grid_dimensions_ubo.bind(COMBAT_GRID_DIMENSIONS_UNIFORM_BINDING);
        s_combat_grid_dimensions_ubo.setData(sizeof(combat_grid_dimensions), &combat_grid_dimensions, 0);

        GridDimensionsGPU collision_grid_dimensions = {
            .grid_size = s_collision_grid_size,
            .grid_dim = COLLISION_GRID_DIM};
        s_collision_grid_dimensions_ubo.bind(COLLISION_GRID_DIMENSIONS_UNIFORM_BINDING);
        s_collision_grid_dimensions_ubo.setData(sizeof(collision_grid_dimensions), &collision_grid_dimensions, 0);

        MapGridDimensionsGPU map_grid_dimensions{
            .map_size = map_size,
            .chunks_in_map_count = CHUNKS_IN_MAP_COUNT,
            .chunk_size = (int)CHUNK_SIZE,
            .tile_dim = (float)TILE_DIM};
        s_map_grid_dimensions_ubo.bind(MAP_GRID_DIMENSIONS_UNIFORM_BINDING);
        s_map_grid_dimensions_ubo.setData(sizeof(map_grid_dimensions), &map_grid_dimensions, 0);
    }

    void init(Assets &assets)
    {
        if (s_initialized)
        {
            return;
        }
        loadShaders();

        initRadixSort();

        //! initialize VBO/VAOs
        glCreateBuffers(1, &s_particles_vbo);
        glCreateVertexArrays(1, &s_particles_vao);
        static constexpr float VERTEX_RECT[6 * 4] = {
            -1, -1, 0, 0,
            -1, +1, 0, 1,
            +1, -1, 1, 0,
            +1, +1, 1, 1,
            +1, -1, 1, 0,
            -1, +1, 0, 1};

        VAOId layout;
        layout.vertex_attirbutes = {
            makeAttribute(utils::Vector2f{}),
            makeAttribute(utils::Vector2f{})};
        layout.vertex_size = 2 * 4 + 2 * 4; //! 2 floats for pos, 2 float for tex

        glBindVertexArray(s_particles_vao);
        glBindBuffer(GL_ARRAY_BUFFER, s_particles_vbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(VERTEX_RECT), VERTEX_RECT, GL_STATIC_DRAW);
        std::size_t offset = 0;
        std::size_t attrib_id = 0;
        for (auto attrib : layout.vertex_attirbutes)
        {
            glEnableVertexAttribArray(attrib_id);

            glVertexAttribPointer(attrib_id,
                                  attrib.count,
                                  attrib.type_id,
                                  attrib.is_normalized,
                                  layout.vertex_size, (void *)(offset));
            glCheckError();

            glVertexAttribDivisor(attrib_id, 0);
            attrib_id++;
            offset += attrib.size;
        }
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);

        //! initialize SSBOs and UBOs
        for (auto &res : s_event_queue_resources)
        {
            constexpr uint32_t ZEROS[2] = {0, 0};
            res.queue_ssbo.initialize(GlBufferType::SSBO, sizeof(EventQueueGPU));
            res.queue_ssbo.setData(8, &ZEROS, offsetof(EventQueueGPU, first));
            glClearNamedBufferData(res.queue_ssbo.getHandle(), GL_R8UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, &ZERO);
            glCheckError();

            GLbitfield flags = GL_MAP_READ_BIT | GL_MAP_PERSISTENT_BIT; // | GL_MAP_COHERENT_BIT;
            glCreateBuffers(1, &res.staging_buffer_ssbo);
            glBindBuffer(GL_SHADER_STORAGE_BUFFER, res.staging_buffer_ssbo);
            glBufferStorage(GL_SHADER_STORAGE_BUFFER,
                            sizeof(EventQueueGPU),
                            nullptr,
                            flags);
            void *mapped_ptr = glMapBufferRange(GL_SHADER_STORAGE_BUFFER,
                                                0,
                                                sizeof(EventQueueGPU),
                                                flags);
            glCheckError();
            res.mapped_data = static_cast<EventQueueGPU *>(mapped_ptr);
        }
        s_combat_grid_ssbo.initialize(GlBufferType::SSBO, sizeof(CombatGridCellGPU) * s_combat_grid_size.x * s_combat_grid_size.y);
        s_search_grid_ssbo.initialize(GlBufferType::SSBO, sizeof(SearchGridCellGPU) * s_combat_grid_size.x * s_combat_grid_size.y);
        s_search_grid_results_ssbo.initialize(GlBufferType::SSBO, sizeof(SearchGridCellGPU) * s_combat_grid_size.x * s_combat_grid_size.y);

        s_agents_array_ssbo.initialize(GlBufferType::SSBO, sizeof(AgentsDataGPU));
        s_agents_free_ids_ssbo.initialize(GlBufferType::SSBO, 4u + MAX_AGENTS_COUNT * sizeof(uint32_t));
        s_agents_deaths_ssbo.initialize(GlBufferType::SSBO, sizeof(AgentDeathsBufferGPU));
        s_agent_modifiers_ssbo.initialize(GlBufferType::SSBO, sizeof(AgentModifiersBufferGPU));
        s_new_agents_ssbo.initialize(GlBufferType::SSBO, sizeof(NewAgentsGPU));
        s_alive_in_ssbo.initialize(GlBufferType::SSBO, sizeof(uint32_t) + MAX_AGENTS_COUNT * sizeof(uint32_t));
        s_alive_out_ssbo.initialize(GlBufferType::SSBO, sizeof(uint32_t) + MAX_AGENTS_COUNT * sizeof(uint32_t));
        s_alive_in_ssbo.initialize(GlBufferType::SSBO, sizeof(uint32_t) + MAX_AGENTS_COUNT * sizeof(uint32_t));
        s_alive_out_ssbo.initialize(GlBufferType::SSBO, sizeof(uint32_t) + MAX_AGENTS_COUNT * sizeof(uint32_t));
        s_swarm_agents_alive_in_ssbo.initialize(GlBufferType::SSBO, sizeof(uint32_t) + MAX_AGENTS_COUNT * sizeof(uint32_t));
        s_swarm_agents_alive_out_ssbo.initialize(GlBufferType::SSBO, sizeof(uint32_t) + MAX_AGENTS_COUNT * sizeof(uint32_t));

        s_damage_events_ssbo.initialize(
            GlBufferType::SSBO,
            16 + MAX_DAMAGE_EVENTS_COUNT * sizeof(DamageEvent));
        s_unit_stats_ssbo.initialize(GlBufferType::SSBO, AGENT_TYPES_COUNT * sizeof(AgentStats));
        glClearNamedBufferData(s_unit_stats_ssbo.getHandle(), GL_R8UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, &ZERO);

        //! initialize agent stats for reading to CPU
        glCreateBuffers(1, &s_unit_stats_staging_buffer);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, s_unit_stats_staging_buffer);
        glBufferStorage(GL_SHADER_STORAGE_BUFFER,
                        AGENT_TYPES_COUNT * sizeof(AgentStats),
                        nullptr,
                        GL_MAP_READ_BIT | GL_MAP_PERSISTENT_BIT);
        void *stats_mapped_ptr = glMapBufferRange(GL_SHADER_STORAGE_BUFFER,
                                                  0,
                                                  AGENT_TYPES_COUNT * sizeof(AgentStats),
                                                  GL_MAP_READ_BIT | GL_MAP_PERSISTENT_BIT);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
        glCheckError();
        s_unit_stats_mapped_data = static_cast<AgentStats *>(stats_mapped_ptr);

        s_projectiles_array_ssbo.initialize(GlBufferType::SSBO, sizeof(ProjectilesDataGPU));
        s_new_projectiles_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_PROJECTILES_COUNT * sizeof(ProjectileGPU));
        s_alive_projectiles_in_ssbo.initialize(GlBufferType::SSBO, 4 * sizeof(uint32_t) + MAX_PROJECTILES_COUNT * sizeof(ProjectileGPU));
        s_alive_projectiles_out_ssbo.initialize(GlBufferType::SSBO, 4 * sizeof(uint32_t) + MAX_PROJECTILES_COUNT * sizeof(ProjectileGPU));

        s_status_effects_array_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_STATUS_EFFECTS_COUNT * sizeof(StatusEffectGPU));
        s_status_effects_free_ids_ssbo.initialize(GlBufferType::SSBO, 4 + MAX_STATUS_EFFECTS_COUNT * sizeof(uint32_t));
        s_new_status_effects_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_STATUS_EFFECTS_COUNT * sizeof(StatusEffectGPU));
        s_filtered_new_status_effects_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_STATUS_EFFECTS_COUNT * sizeof(StatusEffectGPU));
        s_status_effects_alive_in_ssbo.initialize(GlBufferType::SSBO, sizeof(uint32_t) + MAX_STATUS_EFFECTS_COUNT * sizeof(uint32_t));
        s_status_effects_alive_out_ssbo.initialize(GlBufferType::SSBO, sizeof(uint32_t) + MAX_STATUS_EFFECTS_COUNT * sizeof(uint32_t));

        s_new_area_effects_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_AREA_EFFECTS_COUNT * sizeof(AreaEffectGPU));
        s_area_effects_alive_in_ssbo.initialize(GlBufferType::SSBO, 4 * sizeof(uint32_t) + MAX_AREA_EFFECTS_COUNT * sizeof(AreaEffectGPU));
        s_area_effects_alive_out_ssbo.initialize(GlBufferType::SSBO, 4 * sizeof(uint32_t) + MAX_AREA_EFFECTS_COUNT * sizeof(AreaEffectGPU));

        s_radial_area_effects_alive_in_ssbo.initialize(GlBufferType::SSBO, 4 * sizeof(uint32_t) + MAX_AREA_EFFECTS_COUNT * sizeof(RadialAreaEffect));
        s_radial_area_effects_alive_out_ssbo.initialize(GlBufferType::SSBO, 4 * sizeof(uint32_t) + MAX_AREA_EFFECTS_COUNT * sizeof(RadialAreaEffect));

        s_chains_alive_in_ssbo.initialize(GlBufferType::SSBO, 4 * sizeof(uint32_t) + MAX_AREA_EFFECTS_COUNT * sizeof(ChainLinkGPU));
        s_chains_alive_out_ssbo.initialize(GlBufferType::SSBO, 4 * sizeof(uint32_t) + MAX_AREA_EFFECTS_COUNT * sizeof(ChainLinkGPU));

        s_beams_alive_in_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_AREA_EFFECTS_COUNT * sizeof(BeamGPU));
        s_beams_alive_out_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_AREA_EFFECTS_COUNT * sizeof(BeamGPU));
        s_grid_colliders_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_AREA_EFFECTS_COUNT * 10 * 2 * sizeof(uint32_t));

        s_new_spawners_ssbo.initialize(GlBufferType::SSBO, sizeof(NewSpawnersGPU));
        s_spawners_array_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_AREA_EFFECTS_COUNT * sizeof(SpawnerGPU));
        s_spawners_alive_in_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_AREA_EFFECTS_COUNT * sizeof(uint32_t));
        s_spawners_alive_out_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_AREA_EFFECTS_COUNT * sizeof(uint32_t));
        s_spawner_agent_links_alive_in_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_AGENTS_COUNT * 2 * sizeof(uint32_t));
        s_spawner_agent_links_alive_out_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_AGENTS_COUNT * 2 * sizeof(uint32_t));

        s_new_lights_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_TOWERS_COUNT * sizeof(LightGPU));
        s_lights_array_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_TOWERS_COUNT * sizeof(LightGPU));
        s_lights_alive_in_ssbo.initialize(GlBufferType::SSBO, 4 + MAX_TOWERS_COUNT * sizeof(uint32_t));
        s_lights_alive_out_ssbo.initialize(GlBufferType::SSBO, 4 + MAX_TOWERS_COUNT * sizeof(uint32_t));

        s_new_towers_ssbo.initialize(GlBufferType::SSBO, sizeof(NewTowersGPU));
        s_towers_alive_in_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_TOWERS_COUNT * sizeof(TowerGPU));
        s_towers_alive_out_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_TOWERS_COUNT * sizeof(TowerGPU));

        s_units_array_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_UNITS_COUNT * sizeof(UnitSentToGpu));
        s_unit_to_agents_ssbo.initialize(GlBufferType::SSBO, 4 + MAX_UNITS_COUNT * sizeof(uint32_t));
        s_units_alive_in_ssbo.initialize(GlBufferType::SSBO, 4 * sizeof(uint32_t) + MAX_UNITS_COUNT * sizeof(UnitGpu));
        s_units_alive_out_ssbo.initialize(GlBufferType::SSBO, 4 * sizeof(uint32_t) + MAX_UNITS_COUNT * sizeof(UnitGpu));
        s_new_units_ssbo.initialize(GlBufferType::SSBO, sizeof(NewUnitsGPU));
        s_selected_units_ssbo.initialize(GlBufferType::SSBO, 4 + MAX_UNITS_COUNT * sizeof(uint32_t));

        s_sprite_comps_array_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_SPRITE_COMPS_COUNT * sizeof(SpriteGPU));
        s_sprite_comps_alive_in_ssbo.initialize(GlBufferType::SSBO, sizeof(uint32_t) + MAX_SPRITE_COMPS_COUNT * sizeof(uint32_t));
        s_sprite_comps_alive_out_ssbo.initialize(GlBufferType::SSBO, sizeof(uint32_t) + MAX_SPRITE_COMPS_COUNT * sizeof(uint32_t));

        glCheckError();

        s_beam_instances_buffer.initialize(GlBufferType::SSBO, 16 + MAX_SPRITE_COMPS_COUNT * sizeof(BeamVertexAttribute));
        VAOId beams_layout;
        beams_layout.vertex_attirbutes = {makeAttribute<Vec2>(), makeAttribute<Vec2>()};
        beams_layout.vertex_size = 2 * sizeof(Vec2);
        beams_layout.instanced_attributes = {
            makeAttribute<Color>(), makeAttribute<Color>(),
            makeAttribute<Vec2>(), makeAttribute<Vec2>(),
            makeAttribute<float>(), makeAttribute<float>(), makeAttribute<float>(), makeAttribute<float>()};
        beams_layout.instance_size = sizeof(BeamVertexAttribute);
        s_beams_vertex_array.init(beams_layout, 0, s_particles_vbo, 16, s_beam_instances_buffer.getHandle());

        s_blob_instances_buffer.initialize(GlBufferType::SSBO, 16 + MAX_SPRITE_COMPS_COUNT * sizeof(BlobVertexAttributes));
        VAOId blobs_layout;
        blobs_layout.vertex_attirbutes = {makeAttribute<Vec2>(), makeAttribute<Vec2>()};
        blobs_layout.vertex_size = 2 * sizeof(Vec2);
        blobs_layout.instanced_attributes = {
            makeAttribute<Color>(), makeAttribute<Color>(),
            makeAttribute<Vec2>(),
            makeAttribute<float>(), makeAttribute<float>(),
            makeAttribute<uint32_t>(), makeAttribute<uint32_t>(), makeAttribute<float>(), makeAttribute<float>()};
        blobs_layout.instance_size = sizeof(BlobVertexAttributes);
        s_blobs_vertex_array.init(blobs_layout, 0, s_particles_vbo, 16, s_blob_instances_buffer.getHandle());

        s_tri_instances_buffer.initialize(GlBufferType::SSBO, 16 + MAX_SPRITE_COMPS_COUNT * sizeof(TriVertexAttributes));
        VAOId tris_layout;
        tris_layout.vertex_attirbutes = {makeAttribute<Vec2>(), makeAttribute<Vec2>()};
        tris_layout.vertex_size = 2 * sizeof(Vec2);
        tris_layout.instanced_attributes = {
            makeAttribute<Color>(), makeAttribute<Color>(),
            makeAttribute<Vec2>(), makeAttribute<Vec2>(),
            makeAttribute<float>(),
            makeAttribute<float>(), makeAttribute<uint32_t>(), makeAttribute<float>(), makeAttribute<float>()};
        tris_layout.instance_size = sizeof(TriVertexAttributes);
        s_tris_vertex_array.init(tris_layout, 0, s_particles_vbo, 16, s_tri_instances_buffer.getHandle());

        MAKE_INSTANCED_VERTEX_ARRAY(rounded_rect, RoundedRectVertexAttributes,
                                    Color,
                                    Color,
                                    Vec2,
                                    Vec2,
                                    float,
                                    float,
                                    float,
                                    float);

        MAKE_INSTANCED_VERTEX_ARRAY(gun_tower, GunTowerVertexAttributes,
                                    Color,
                                    Color,
                                    Vec2,
                                    Vec2,
                                    float,
                                    float,
                                    uint32_t,
                                    uint32_t,
                                    float,
                                    uint32_t,
                                    float,
                                    uint32_t,
                                    float);

        MAKE_INSTANCED_VERTEX_ARRAY(gun_tank, GunTankVertexAttributes,
                                    Color,
                                    Color,
                                    Vec2,
                                    Vec2,
                                    float,
                                    float,
                                    uint32_t,
                                    uint32_t,
                                    float,
                                    uint32_t,
                                    float,
                                    uint32_t,
                                    float);

        s_draw_shape_sorted_indices_buffer.initialize(GlBufferType::SSBO, (1024 * 1024 + 1) * sizeof(uint32_t));
        // s_draw_shape_instances_buffer.initialize(GlBufferType::SSBO, (MAX_AGENTS_COUNT * 2) * sizeof(ShapeVertexAttributes));
        MAKE_INSTANCED_VERTEX_ARRAY(draw_shape, ShapeVertexAttributes);
        MAKE_INSTANCED_VERTEX_ARRAY(animated_shape, ShapeAnimation);
        // MAKE_INSTANCED_VERTEX_ARRAY(draw_shape, ShapeVertexAttributes,
        //                             Color,
        //                             Color,
        //                             Vec2,
        //                             Vec2,
        //                             float,
        //                             float,
        //                             float,
        //                             float,
        //                             uint32_t,
        //                             uint32_t,
        //                             uint32_t,
        //                             uint32_t);

        struct SpriteAtlas
        {
            alignas(16) Rectf tex_rects[TOWERS_TILE_ATLAS_SIZE];
        };
        SpriteAtlas s_sprite_atlas;
        s_sprite_atlas.tex_rects[0] = assets.atlases.getNormalizedRect(spriteId("LaserGun"));
        s_sprite_atlas.tex_rects[4] = assets.atlases.getNormalizedRect(spriteId("Station"));
        s_sprite_atlas.tex_rects[5] = assets.atlases.getNormalizedRect(spriteId("Karen"));

        s_combat_grid_dimensions_ubo.initialize(GlBufferType::UBO, sizeof(GridDimensionsGPU));
        s_collision_grid_dimensions_ubo.initialize(GlBufferType::UBO, sizeof(GridDimensionsGPU));
        s_map_grid_dimensions_ubo.initialize(GlBufferType::UBO, sizeof(MapGridDimensionsGPU));
        s_new_spawner_agent_ubo.initialize(GlBufferType::UBO, sizeof(NewSpawnerAgentGPU));
        s_sprite_atlas_ubo.initialize(GlBufferType::UBO, sizeof(SpriteAtlas));
        s_agent_bases_ubo.initialize(GlBufferType::UBO, sizeof(agents::g_agent_bases), agents::g_agent_bases.data());
        s_sprite_atlas_ubo.bind(0);
        s_sprite_atlas_ubo.setData(sizeof(SpriteAtlas), &s_sprite_atlas, 0);
        Upgrades default_upgrades = defaultUpgrades();
        s_upgrades_ubo.initialize(GlBufferType::UBO, sizeof(Upgrades), &default_upgrades);

        //! init arrays by settings freelist head to null and
        //! by using a specialized shader
        // struct
        // {
        //     uint32_t freelist_head = NULL_AGENT_ID_GPU;
        //     uint32_t agents_count = 0;
        //     uint32_t agetns_max_count = 0;
        // } init_data;
        // s_agents_array_ssbo.setData(sizeof(init_data), &init_data, 0);
        // s_projectiles_array_ssbo.setData(sizeof(init_data), &init_data, 0);
        // s_status_effects_array_ssbo.setData(sizeof(init_data), &init_data, 0);
        GLubyte zero = 0u;
        glClearNamedBufferData(s_agents_array_ssbo.getHandle(), GL_R8UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, &zero);
        glClearNamedBufferData(s_projectiles_array_ssbo.getHandle(), GL_R8UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, &zero);
        glClearNamedBufferData(s_sprite_comps_array_ssbo.getHandle(), GL_R8UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, &zero);
        glClearNamedBufferData(s_status_effects_array_ssbo.getHandle(), GL_R8UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, &zero);
        glClearNamedBufferData(s_lights_array_ssbo.getHandle(), GL_R8UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, &zero);
        glCheckError();

        //! initialize INDIRECT command buffers
        ComputeDispatchCommand update_dispatch_command_buffer[COMMAND_DISPATCH_BUFFER_SIZE];
        s_indirect_dispatch_update_command_buffer.initialize(GlBufferType::IndirectCompute,
                                                             sizeof(update_dispatch_command_buffer));

        DrawDispatchCommand draw_dispatch_buffer[DRAW_DISPATCH_BUFFER_SIZE];
        s_indirect_draw_command_buffer.initialize(GlBufferType::IndirectDraw,
                                                  sizeof(draw_dispatch_buffer));
        //! for some reason it does not work without doing it like this!!!????
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());
        glBufferData(GL_DISPATCH_INDIRECT_BUFFER, sizeof(update_dispatch_command_buffer), (const void *)&update_dispatch_command_buffer, GL_STATIC_DRAW);
        glBindBuffer(GL_DRAW_INDIRECT_BUFFER, s_indirect_draw_command_buffer.getHandle());
        glBufferData(GL_DRAW_INDIRECT_BUFFER, sizeof(draw_dispatch_buffer), (const void *)&draw_dispatch_buffer, GL_STATIC_DRAW);
        glCheckError();

        //! label buffers
        LABEL_BUFFER(s_indirect_dispatch_update_command_buffer);
        LABEL_BUFFER(s_indirect_draw_command_buffer);
        LABEL_BUFFER(s_sprite_atlas_ubo);
        LABEL_AND_ZERO_BUFFER(s_agent_modifiers_ssbo);
        LABEL_AND_ZERO_BUFFER(s_grid_colliders_ssbo);
        LABEL_AND_ZERO_BUFFER(s_agents_deaths_ssbo);
        LABEL_AND_ZERO_BUFFER(s_agents_array_ssbo);
        LABEL_AND_ZERO_BUFFER(s_projectiles_array_ssbo);
        LABEL_AND_ZERO_BUFFER(s_combat_grid_ssbo);
        LABEL_AND_ZERO_BUFFER(s_search_grid_ssbo);
        LABEL_AND_ZERO_BUFFER(s_search_grid_results_ssbo);
        LABEL_AND_ZERO_BUFFER(s_alive_in_ssbo);
        LABEL_AND_ZERO_BUFFER(s_alive_out_ssbo);
        LABEL_AND_ZERO_BUFFER(s_agents_free_ids_ssbo);
        LABEL_AND_ZERO_BUFFER(s_new_agents_ssbo);
        LABEL_AND_ZERO_BUFFER(s_new_projectiles_ssbo);
        LABEL_AND_ZERO_BUFFER(s_alive_projectiles_in_ssbo);
        LABEL_AND_ZERO_BUFFER(s_alive_projectiles_out_ssbo);
        LABEL_AND_ZERO_BUFFER(s_status_effects_array_ssbo);
        LABEL_AND_ZERO_BUFFER(s_status_effects_free_ids_ssbo);
        LABEL_AND_ZERO_BUFFER(s_new_status_effects_ssbo);
        LABEL_AND_ZERO_BUFFER(s_filtered_new_status_effects_ssbo);
        LABEL_AND_ZERO_BUFFER(s_status_effects_alive_in_ssbo);
        LABEL_AND_ZERO_BUFFER(s_status_effects_alive_out_ssbo);
        LABEL_AND_ZERO_BUFFER(s_new_area_effects_ssbo);
        LABEL_AND_ZERO_BUFFER(s_area_effects_alive_in_ssbo);
        LABEL_AND_ZERO_BUFFER(s_area_effects_alive_out_ssbo);
        LABEL_AND_ZERO_BUFFER(s_radial_area_effects_alive_in_ssbo);
        LABEL_AND_ZERO_BUFFER(s_radial_area_effects_alive_out_ssbo);
        LABEL_AND_ZERO_BUFFER(s_new_towers_ssbo);
        LABEL_AND_ZERO_BUFFER(s_towers_alive_in_ssbo);
        LABEL_AND_ZERO_BUFFER(s_towers_alive_out_ssbo);
        LABEL_AND_ZERO_BUFFER(s_units_array_ssbo);
        LABEL_AND_ZERO_BUFFER(s_unit_to_agents_ssbo);
        LABEL_AND_ZERO_BUFFER(s_new_units_ssbo);
        LABEL_AND_ZERO_BUFFER(s_units_alive_in_ssbo);
        LABEL_AND_ZERO_BUFFER(s_units_alive_out_ssbo);
        LABEL_AND_ZERO_BUFFER(s_sprite_comps_array_ssbo);
        LABEL_AND_ZERO_BUFFER(s_sprite_comps_alive_in_ssbo);
        LABEL_AND_ZERO_BUFFER(s_sprite_comps_alive_out_ssbo);
        LABEL_AND_ZERO_BUFFER(s_spawners_array_ssbo);
        LABEL_AND_ZERO_BUFFER(s_spawners_alive_in_ssbo);
        LABEL_AND_ZERO_BUFFER(s_spawners_alive_out_ssbo);
        LABEL_AND_ZERO_BUFFER(s_new_spawners_ssbo);
        LABEL_AND_ZERO_BUFFER(s_lights_array_ssbo);
        LABEL_AND_ZERO_BUFFER(s_lights_alive_in_ssbo);
        LABEL_AND_ZERO_BUFFER(s_lights_alive_out_ssbo);
        LABEL_AND_ZERO_BUFFER(s_new_lights_ssbo);
        LABEL_AND_ZERO_BUFFER(s_beams_alive_in_ssbo);
        LABEL_AND_ZERO_BUFFER(s_beams_alive_out_ssbo);
        LABEL_AND_ZERO_BUFFER(s_chains_alive_in_ssbo);
        LABEL_AND_ZERO_BUFFER(s_chains_alive_out_ssbo);
        LABEL_AND_ZERO_BUFFER(s_draw_shape_instances_buffer);
        LABEL_AND_ZERO_BUFFER(s_tri_instances_buffer);
        LABEL_AND_ZERO_BUFFER(s_beam_instances_buffer);
        LABEL_AND_ZERO_BUFFER(s_blob_instances_buffer);
        LABEL_AND_ZERO_BUFFER(s_sprite_comps_alive_in_ssbo);
        LABEL_AND_ZERO_BUFFER(s_sprite_comps_alive_out_ssbo);
        LABEL_AND_ZERO_BUFFER(s_combat_grid_dimensions_ubo);
        LABEL_AND_ZERO_BUFFER(s_collision_grid_dimensions_ubo);
        LABEL_AND_ZERO_BUFFER(s_map_grid_dimensions_ubo);
        LABEL_AND_ZERO_BUFFER(s_simulated_agents_alive_in_ssbo);
        LABEL_AND_ZERO_BUFFER(s_simulated_agents_alive_out_ssbo);
        LABEL_AND_ZERO_BUFFER(s_swarm_agents_alive_in_ssbo);
        LABEL_AND_ZERO_BUFFER(s_swarm_agents_alive_out_ssbo);
        LABEL_AND_ZERO_BUFFER(s_damage_events_ssbo);
        LABEL_AND_ZERO_BUFFER(s_unit_stats_ssbo);

        s_agents_free_ids_ssbo.bind(0);
        s_agents_free_ids_ssbo.setData(4, &ZERO, 0);
        s_shaders.getShader(index_of<"InitFreelist">()).use();
        glDispatchCompute(MAX_AGENTS_COUNT, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();

        s_status_effects_free_ids_ssbo.bind(0);
        s_status_effects_free_ids_ssbo.setData(4, &ZERO, 0);
        s_shaders.getShader(index_of<"InitFreelist">()).use();
        glDispatchCompute(MAX_STATUS_EFFECTS_COUNT, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();

        s_initialized = true;
    }

    void loadShaders()
    {
        std::filesystem::path absolute_path = {std::string{RESOURCES_DIR} + "Shaders/enemies/"};

        std::array<std::vector<ShaderRepresentation>, std::tuple_size_v<decltype(SHADER_IDS)>> pipelines;
        pipelines[index_of<"ScatterCellIds">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/scatterCellIds.comp"}},
        };
        pipelines[index_of<"CountingSortWriteCommand">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"unit/countingSortWriteCommand.comp"}},
        };
        pipelines[index_of<"CountingSortWriteCommandGrid">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"unit/countingSortWriteCommandGrid.comp"}},
        };
        pipelines[index_of<"CountingSortCount">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"unit/countingSortCount.comp"}},
        };
        pipelines[index_of<"CountingSortSortGrid">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"unit/countingSortSortGrid.comp"}},
        };
        pipelines[index_of<"FillAgentCollisionGrid">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/fillAgentCollisionGrid.comp"}},
        };
        pipelines[index_of<"Prescan">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"unit/prefixScan.comp"}},
        };
        pipelines[index_of<"PrescanCollect">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"unit/prefixCollect.comp"}},
        };
        pipelines[index_of<"CountingSortSort">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"unit/countingSortSort.comp"}},
        };
        pipelines[index_of<"CountingSortWriteCommandGeneral">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"../CountingSort/countingSortWriteCommand.comp"}},
        };
        pipelines[index_of<"CountingSortSortGeneral">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"../CountingSort/countingSortSort2.comp"}},
        };
        pipelines[index_of<"CountingSortCountGeneral">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"../CountingSort/countingSortCount.comp"}},
        };

        //! #######################################
        //! ##############RADIX SORT###############
        //! #######################################
        pipelines[index_of<"RadixSortCount">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/radixCount.comp"}},
        };
        pipelines[index_of<"RadixSortScan">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/radixScan.comp"}},
        };
        pipelines[index_of<"RadixSortScatter">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/radixScatter.comp"}},
        };
        pipelines[index_of<"RadixSortCountInds">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/radixCountInds.comp"}},
        };
        pipelines[index_of<"RadixSortScanInds">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/radixScanInds.comp"}},
        };
        pipelines[index_of<"RadixSortScatterInds">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/radixScatterInds.comp"}},
        };
        pipelines[index_of<"WriteCommandRadix">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/writeCommandRadix.comp"}},
        };
        pipelines[index_of<"ExtractSimulationData">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/extractSimulationData.comp"}},
        };
        pipelines[index_of<"SimulateAgents">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/simulateAgents.comp"}},
        };
        pipelines[index_of<"SimulateAgentsForce">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/simulateAgentsForce.comp"}},
        };
        pipelines[index_of<"SimulateAgentsSolver">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/simulateAgentsSolver.comp"}},
        };
        pipelines[index_of<"SimulateAgentsIntegrate">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/simulateAgentsIntegrate.comp"}},
        };
        pipelines[index_of<"ReturnSimulationData">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/returnSimulationData.comp"}},
        };
        pipelines[index_of<"UpdateAgentsSimple">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/updateAgentsSimple.comp"}},
        };
        pipelines[index_of<"DrawSwarmAgents">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/drawSwarmAgents.comp"}},
        };

        //! #######################################
        //! ##############SEARCHGRID###############
        //! #######################################
        pipelines[index_of<"SearchGridClear">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"target/clearSearchGrid.comp"}},
        };
        pipelines[index_of<"SearchGridUpdate">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"target/updateSearchGrid.comp"}},
        };
        pipelines[index_of<"SearchGridPopulate">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"target/populateSearchGrid.comp"}},
        };

        //! #######################################
        //! ##############MODIFIERS################
        //! #######################################
        pipelines[index_of<"ClearAgentModifiers">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/clearAgentModifiers.comp"}},
        };
        pipelines[index_of<"ApplyAgentModifiers">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/applyAgentModifiers.comp"}},
        };
        pipelines[index_of<"ParseDamageEvents">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"unit/parseDamageEvents.comp"}},
        };
        pipelines[index_of<"ApplyHealthModifiers">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/applyHealthModifiers.comp"}},
        };

        //! #######################################
        //! ##############PROJECTILES##############
        //! #######################################
        pipelines[index_of<"SpawnProjectiles">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"projectiles/spawnProjectiles.comp"}},
        };
        pipelines[index_of<"UpdateProjectiles">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"projectiles/updateProjectile.comp"}},
        };
        pipelines[index_of<"DrawProjectile">()] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"projectiles/drawProjectile.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"projectiles/drawProjectile.frag"}},
        };

        //! ##################################
        //! ##############TOWERS##############
        //! ##################################
        pipelines[index_of<"UpdateTowers">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"towers/updateTower.comp"}},
        };
        pipelines[index_of<"KillTowers">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"towers/killTower.comp"}},
        };
        pipelines[index_of<"SpawnTowers">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"towers/spawnTower.comp"}},
        };

        //! ##################################
        //! ##############UNITS###############
        //! ##################################
        pipelines[index_of<"UpdateUnits">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"unit/updateUnit.comp"}},
        };
        pipelines[index_of<"DrawUnits">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"unit/drawUnit.comp"}},
        };
        pipelines[index_of<"SpawnUnits">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"unit/spawnUnit.comp"}},
        };
        pipelines[index_of<"KillUnits">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"unit/killUnit.comp"}},
        };
        pipelines[index_of<"EraseUnits">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"unit/eraseUnitsFromCPU.comp"}},
        };
        pipelines[index_of<"DrawSelectedUnit">()] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"unit/drawSelectedUnit.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"unit/drawSelectedUnit.frag"}},
        };

        //! #####################################
        //! ##############SPAWNERSS##############
        //! #####################################
        pipelines[index_of<"SpawnSpawners">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"spawners/spawnSpawner.comp"}},
        };
        pipelines[index_of<"UpdateSpawners">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"spawners/updateSpawner.comp"}},
        };
        pipelines[index_of<"ActivateSpawners">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"spawners/activateSpawner.comp"}},
        };
        pipelines[index_of<"UpdateSpawnerAgentLinks">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"spawners/updateSpawnerAgentLink.comp"}},
        };

        //! ##################################
        //! ##############AGENTS##############
        //! ##################################
        pipelines[index_of<"DistributeOnGrid">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/distributeOnGrid.comp"}},
        };
        pipelines[index_of<"InitFreelist">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/initFreelist.comp"}},
        };
        pipelines[index_of<"SpawnAgents">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/spawnEntities.comp"}},
        };
        pipelines[index_of<"KillAgents">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/killEntities.comp"}},
        };
        pipelines[index_of<"KillSimulatedAgents">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/killSimulatedAgents.comp"}},
        };
        pipelines[index_of<"KillAllEnemies">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/killAllEnemies.comp"}},
        };
        pipelines[index_of<"ZeroGrid">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"zeroNeighbourGrid.comp"}},
        };
        pipelines[index_of<"ZeroCombatGrid">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"zeroCombatGrid.comp"}},
        };
        pipelines[index_of<"FindTarget">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/findTarget.comp"}},
        };
        //! ###################################
        //! ##############DRAWING##############
        //! ###################################
        pipelines[index_of<"DrawBlob">()] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"render/drawBlob.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"render/drawBlob.frag"}},
        };
        pipelines[index_of<"DrawTriangle">()] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"render/drawTri.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"render/drawTri.frag"}},
        };
        pipelines[index_of<"DrawGunTower">()] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"render/drawGunTower.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"render/drawGunTower.frag"}},
        };
        pipelines[index_of<"DrawRoundedRect">()] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"render/drawRect.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"render/drawRect.frag"}},
        };
        pipelines[index_of<"DrawGunTank">()] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"render/drawGunTank.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"render/drawGunTank.frag"}},
        };
        pipelines[index_of<"DrawShape">()] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"render/drawShape2.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"render/drawShape.frag"}},
        };
        pipelines[index_of<"DrawShapeTest">()] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"render/drawShapeTest.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"render/drawShapeTest.frag"}},
        };
        pipelines[index_of<"DrawShapeAnimation">()] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"render/drawAnimatedShape.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"render/drawAnimatedShape.frag"}},
        };
        pipelines[index_of<"DrawMapOnMinimap">()] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"minimap/drawMapOnMinimap.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"minimap/drawMapOnMinimap.frag"}},
        };
        pipelines[index_of<"DrawAgentsOnMinimap">()] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"minimap/drawAgentsOnMinimap.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"minimap/drawAgentsOnMinimap.frag"}},
        };
        pipelines[index_of<"DrawViewOnMinimap">()] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"minimap/drawViewOnMinimap.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"minimap/drawViewOnMinimap.frag"}},
        };
        pipelines[index_of<"DrawTargetLine">()] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"agent/drawTargetLine.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"agent/drawTargetLine.frag"}},
        };

        pipelines[index_of<"DrawTowers">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"towers/drawTower.comp"}},
        };
        pipelines[index_of<"AnimateTowersUI">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"towers/animateTower.comp"}},
        };
        pipelines[index_of<"DrawTowerModel">()] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"agent/drawTowerModel.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"agent/drawModel.frag"}},
        };
        pipelines[index_of<"DrawTowerHealthBar">()] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"towers/drawHealthBar.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"towers/drawHealthBar.frag"}},
        };
        pipelines[index_of<"DrawUnitHealthBar">()] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"unit/drawHealthBar.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"unit/drawHealthBar.frag"}},
        };
        pipelines[index_of<"DrawBeam">()] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"render/drawBeam.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"render/drawBeam.frag"}},
        };
        //! ##################################
        //! ##############SPRITES#############
        //! ##################################
        pipelines[index_of<"UpdateSprite">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"render/updateSprite.comp"}},
        };
        pipelines[index_of<"DrawSprite">()] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"render/drawSprite.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"render/drawSprite.frag"}},
        };
        //! ##################################
        //! ##############LIGHTS##############
        //! ##################################
        pipelines[index_of<"SpawnLights">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"lights/spawnLight.comp"}},
        };
        pipelines[index_of<"UpdateLights">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"lights/updateLight.comp"}},
        };
        pipelines[index_of<"DrawLight">()] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"lights/drawLight.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"lights/drawLight.frag"}},
        };
        //! ###################################
        //! ##############STATUSES#############
        //! ###################################
        pipelines[index_of<"SpawnStatusEffects">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"status/spawnStatusEffect.comp"}},
        };
        pipelines[index_of<"FilterNewStatusEffects">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"status/filterNewStatusEffects.comp"}},
        };
        pipelines[index_of<"ResetStatusEffectList">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"status/resetStatusEffectList.comp"}},
        };
        pipelines[index_of<"UpdateStatusEffect">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"status/updateStatusEffect.comp"}},
        };
        pipelines[index_of<"DrawStatusEffect">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"status/drawStatusEffect.comp"}},
        };
        pipelines[index_of<"ConstructStatusEffectList">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"status/constructStatusEffectList.comp"}},
        };

        pipelines[index_of<"SpawnAreaEffect">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"effects/spawnAreaEffect.comp"}},
        };
        pipelines[index_of<"UpdateAreaEffect">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"effects/updateAreaEffect.comp"}},
        };
        pipelines[index_of<"CollideAreaEffect">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"effects/collideAreaEffect.comp"}},
        };
        pipelines[index_of<"UpdateRadialAreaEffect">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"effects/updateRadialAreaEffect.comp"}},
        };
        pipelines[index_of<"CollideRadialAreaEffect">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"effects/collideRadialAreaEffect.comp"}},
        };
        pipelines[index_of<"UpdateChain">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"chains/updateChain.comp"}},
        };
        pipelines[index_of<"KillChain">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"chains/killChain.comp"}},
        };
        pipelines[index_of<"UpdateBeam">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"effects/updateBeam.comp"}},
        };
        pipelines[index_of<"CollideBeam">()] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"effects/collideBeam.comp"}},
        };
        pipelines[index_of<"DrawAreaEffect">()] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"effects/drawAreaEffect.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"effects/drawAreaEffect.frag"}},
        };
        pipelines[index_of<"DrawRadialAreaEffect">()] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"effects/drawRadialAreaEffect.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"effects/drawRadialAreaEffect.frag"}},
        };
        for (std::size_t shader_index = 0; shader_index < SHADER_IDS.size(); ++shader_index)
        {
            auto &pipeline = pipelines[shader_index];
            for (ShaderRepresentation &item : pipeline)
            {
                //! prepend absolute path
                if (std::holds_alternative<std::filesystem::path>(item.code))
                {
                    auto path = std::get<std::filesystem::path>(item.code);
                    if (!std::filesystem::exists(path))
                    {
                        throw std::runtime_error{"Path: " + (path).string() + " does not exist!"};
                    }
                }
            }
            s_shaders.insertShader(SHADER_IDS[shader_index], pipeline);
        }
    }

    static void radixSortIndices(uint32_t key_bits_count, GlBuffer &indices_in, GlBuffer &indices_out);
    static void preupdateLights(float dt);
    static void updateLights(float dt);
    static void postupdateLights(float dt);

    static void preupdateSpawners(float dt);
    static void updateSpawners(float dt);
    static void postupdateSpawners(float dt);

    static void preupdateTowers(float dt);
    static void updateTowers(float dt);
    static void postupdateTowers(float dt);

    static void preupdateUnits(float dt);
    static void updateUnits(float dt);
    static void postupdateUnits(float dt);

    static void preupdateWeapons(float dt);
    static void updateWeapons(float dt);
    static void postupdateWeapons(float dt);

    static void preupdateStatusEffects(float dt);
    static void updateStatusEffects(float dt);
    static void postupdateStatusEffects(float dt);

    static void preupdateChains(float dt);
    static void updateChains(float dt);
    static void postupdateChains(float dt);

    static void preupdateAreaEffects(float dt);
    static void updateAreaEffects(float dt);
    static void postupdateAreaEffects(float dt);

    static void preupdateProjectiles(float dt);
    static void updateProjectiles(float dt);
    static void postupdateProjectiles(float dt);

    static void preupdateAgents(float dt);
    static void updateAgents(float dt);
    static void postupdateAgents(float dt);

    static void preupdateSprites(float dt);
    static void updateSprites(float dt);
    static void postupdateSprites(float dt);

    void preUpdate(float dt, Vec2 mouse_pos)
    {
        //! bind grid and map dimensions UBOs
        s_combat_grid_dimensions_ubo.bind(COMBAT_GRID_DIMENSIONS_UNIFORM_BINDING);
        s_collision_grid_dimensions_ubo.bind(COLLISION_GRID_DIMENSIONS_UNIFORM_BINDING);
        s_map_grid_dimensions_ubo.bind(MAP_GRID_DIMENSIONS_UNIFORM_BINDING);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, render::s_map_ssbo);
        s_upgrades_ubo.bind(UPGRADES_UNIFORM_BINDING);
        s_agent_bases_ubo.bind(AGENT_BASES_UNIFORM_BINDING);
        s_agent_bases_ubo.setData(sizeof(agents::g_agent_bases), agents::g_agent_bases.data(), 0);

        glCheckError();
        {
            TimingsBlock timings{g_timings, "PreUpdate"};
            PREUPDATE_STAGE(Agents);
            PREUPDATE_STAGE(Chains);
            PREUPDATE_STAGE(AreaEffects);
            PREUPDATE_STAGE(StatusEffects);
            PREUPDATE_STAGE(Towers);
            PREUPDATE_STAGE(Units);
            PREUPDATE_STAGE(Spawners);
            PREUPDATE_STAGE(Lights);
            PREUPDATE_STAGE(Projectiles);
            PREUPDATE_STAGE(Sprites);
        }
    }
    void update(float dt, Vec2 mouse_pos)
    {
        g_time += dt;

        auto tic = utils::timeNow();
        NVTX3_FUNC_RANGE();

        EventQueueResources &queue_resources = s_event_queue_resources[s_gpu_write_queue_index];
        queue_resources.queue_ssbo.bind(EVENT_QUEUE_BUFFER_BINDING);
        glCheckError();

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, render::s_map_ssbo);

        {
            TimingsBlock timings{g_timings, "Update"};

            {
                TimingsBlock timingsx{g_timings, "Statuses"};
                UPDATE_STAGE(StatusEffects);
            }
            {
                TimingsBlock timings2{g_timings, "Chains"};
                UPDATE_STAGE(Chains);
            }
            {
                TimingsBlock timings2{g_timings, "Area Effects"};
                UPDATE_STAGE(AreaEffects);
            }
            {
                TimingsBlock timings5{g_timings, "Projectiles"};
                UPDATE_STAGE(Projectiles);
            }
            {
                TimingsBlock timings3{g_timings, "Agents"};
                UPDATE_STAGE(Agents);
            }
            {
                TimingsBlock timings4{g_timings, "Towers"};
                UPDATE_STAGE(Towers);
            }
            UPDATE_STAGE(Units);
            {
                TimingsBlock timings4{g_timings, "Spawners"};
                UPDATE_STAGE(Spawners);
            }
            UPDATE_STAGE(Lights);
            UPDATE_STAGE(Sprites);
        }
    }

    void postUpdate(float dt, Vec2 mouse_pos)
    {
        {
            TimingsBlock timings{g_timings, "PostUpdate"};
            POSTUPDATE_STAGE(AreaEffects);
            POSTUPDATE_STAGE(Chains);
            POSTUPDATE_STAGE(StatusEffects);
            POSTUPDATE_STAGE(Agents);
            POSTUPDATE_STAGE(Towers);
            POSTUPDATE_STAGE(Units);
            POSTUPDATE_STAGE(Spawners);
            POSTUPDATE_STAGE(Lights);
            POSTUPDATE_STAGE(Projectiles);
            POSTUPDATE_STAGE(Sprites);
        }

        swapBuffers(s_area_effects_alive_in_ssbo, s_area_effects_alive_out_ssbo);
        swapBuffers(s_radial_area_effects_alive_in_ssbo, s_radial_area_effects_alive_out_ssbo);
        swapBuffers(s_status_effects_alive_in_ssbo, s_status_effects_alive_out_ssbo);
        swapBuffers(s_alive_in_ssbo, s_alive_out_ssbo);
        swapBuffers(s_swarm_agents_alive_in_ssbo, s_swarm_agents_alive_out_ssbo);
        swapBuffers(s_simulated_agents_alive_in_ssbo, s_simulated_agents_alive_out_ssbo);
        swapBuffers(s_towers_alive_in_ssbo, s_towers_alive_out_ssbo);
        swapBuffers(s_alive_projectiles_in_ssbo, s_alive_projectiles_out_ssbo);
        swapBuffers(s_spawners_alive_in_ssbo, s_spawners_alive_out_ssbo);
        swapBuffers(s_spawner_agent_links_alive_in_ssbo, s_spawner_agent_links_alive_out_ssbo);
        swapBuffers(s_sprite_comps_alive_in_ssbo, s_sprite_comps_alive_out_ssbo);
        swapBuffers(s_lights_alive_in_ssbo, s_lights_alive_out_ssbo);
        swapBuffers(s_units_alive_in_ssbo, s_units_alive_out_ssbo);
        swapBuffers(s_beams_alive_in_ssbo, s_beams_alive_out_ssbo);
        swapBuffers(s_chains_alive_in_ssbo, s_chains_alive_out_ssbo);

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, AGENTS_ARRAY_BUFFER_BINDING, 0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PROJECTILES_ARRAY_BUFFER_BINDING, 0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, AGENT_DRAW_DISPATCH_BUFFER_BINDING, 0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, AGENT_COMMAND_DISPATCH_BUFFER_BINDING, 0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ALIVE_IN_BUFFER_BINDING, 0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ALIVE_OUT_BUFFER_BINDING, 0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, 0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, NEW_AGENTS_BUFFER_BINDING, 0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, NEW_PROJECTILES_BUFFER_BINDING, 0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, LIGHTS_ARRAY_BUFFER_BINDING, 0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, NEW_LIGHTS_BUFFER_BINDING, 0);
        pathfinding::getPathfindingGridBuffer().unbind();

        glCheckError();
    }

    void preupdateStatusEffects(float dt)
    {
        gpu_utils::writeCommand(s_indirect_dispatch_update_command_buffer,
                                s_status_effects_alive_in_ssbo,
                                STATUS_EFFECTS_COMMAND_DISPATCH_BUFFER_ID,
                                STATUS_EFFECTS_LOCAL_SIZE_X);
        s_status_effects_alive_out_ssbo.bind(STATUS_EFFECTS_ALIVE_OUT_BUFFER_BINDING);
        s_status_effects_alive_out_ssbo.setData(4, &ZERO, 0);
    }

    void preupdateAreaEffects(float dt)
    {
        //! reset out buffers
        s_radial_area_effects_alive_out_ssbo.bind();
        s_radial_area_effects_alive_out_ssbo.setData(sizeof(uint32_t), &ZERO, 0);
        s_area_effects_alive_out_ssbo.bind();
        s_area_effects_alive_out_ssbo.setData(sizeof(uint32_t), &ZERO, 0);
        s_beams_alive_out_ssbo.bind();
        s_beams_alive_out_ssbo.setData(sizeof(uint32_t), &ZERO, 0);

        //! update command buffers
        gpu_utils::writeCommand(s_indirect_dispatch_update_command_buffer,
                                s_radial_area_effects_alive_in_ssbo,
                                RADIAL_AREA_EFFECTS_COMMAND_DISPATCH_BUFFER_ID,
                                1);
        gpu_utils::writeCommand(s_indirect_dispatch_update_command_buffer,
                                s_area_effects_alive_in_ssbo,
                                AREA_EFFECTS_COMMAND_DISPATCH_BUFFER_ID,
                                1);
        gpu_utils::writeCommand(s_indirect_dispatch_update_command_buffer,
                                s_beams_alive_in_ssbo,
                                BEAMS_COMMAND_DISPATCH_BUFFER_ID,
                                1);

        //! send cpu created effects and reset them
        uint32_t new_count = s_new_area_effects.count;
        s_new_area_effects_ssbo.setData(16 + new_count * sizeof(AreaEffectGPU), &s_new_area_effects, 0);
        s_new_area_effects.count = 0;

        uint32_t new_radial_count = s_new_radial_area_effects.count;
        if (new_radial_count > 0)
        {
            s_radial_area_effects_alive_out_ssbo.setData(
                sizeof(uint32_t),
                &new_radial_count,
                0);
            s_radial_area_effects_alive_out_ssbo.setData(
                new_radial_count * sizeof(RadialAreaEffect),
                &s_new_radial_area_effects.area_effects,
                4 * sizeof(uint32_t));
            s_new_radial_area_effects.count = 0;
        }
    }

    void updateAreaEffects(float dt)
    {
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());
        {
            TimingsBlock b{g_timings, "Radials"};
            //!----------------//!
            //!----RADIALS-----//!
            //!----------------//!
            s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
            s_radial_area_effects_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
            s_radial_area_effects_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
            s_grid_colliders_ssbo.bind(PROJECTILES_ARRAY_BUFFER_BINDING);
            s_combat_grid_ssbo.bind(COMBAT_GRID_BUFFER_BINDING);
            s_shaders.getShader(index_of<"UpdateRadialAreaEffect">()).setUniform("u_dt", dt);
            s_shaders.getShader(index_of<"UpdateRadialAreaEffect">()).use();
            glDispatchComputeIndirect(RADIAL_AREA_EFFECTS_COMMAND_DISPATCH_BUFFER_OFFSET);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glCheckError();

            gpu_utils::writeCommand(s_indirect_dispatch_update_command_buffer,
                                    s_grid_colliders_ssbo,
                                    COLLIDERS_COMMAND_DISPATCH_BUFFER_ID,
                                    BEAMS_LOCAL_SIZE_X);

            s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
            s_agents_deaths_ssbo.bind(NEW_AGENTS_BUFFER_BINDING);
            s_radial_area_effects_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
            s_grid_colliders_ssbo.bind(PROJECTILES_ARRAY_BUFFER_BINDING);
            s_new_status_effects_ssbo.bind(STATUS_EFFECTS_ALIVE_IN_BUFFER_BINDING);
            s_combat_grid_ssbo.bind(COMBAT_GRID_BUFFER_BINDING);
            s_agent_modifiers_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
            s_damage_events_ssbo.bind(DAMAGE_EVENTS_BUFFER_BINDING);
            s_shaders.getShader(index_of<"CollideRadialAreaEffect">()).setUniform("u_dt", dt);
            s_shaders.getShader(index_of<"CollideRadialAreaEffect">()).use();
            glDispatchComputeIndirect(COLLIDERS_COMMAND_DISPATCH_BUFFER_OFFSET);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glCheckError();
            //! reset beam colliders for next frame
            s_grid_colliders_ssbo.setData(sizeof(uint32_t), &ZERO, 0);
        }
        {
            TimingsBlock b{g_timings, "Areas"};
            //!--------------//!
            //!----AREAS-----//!
            //!--------------//!
            s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
            s_area_effects_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
            s_area_effects_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
            s_grid_colliders_ssbo.bind(PROJECTILES_ARRAY_BUFFER_BINDING);
            s_combat_grid_ssbo.bind(COMBAT_GRID_BUFFER_BINDING);
            s_shaders.getShader(index_of<"UpdateAreaEffect">()).setUniform("u_dt", dt);
            s_shaders.getShader(index_of<"UpdateAreaEffect">()).use();
            glDispatchComputeIndirect(AREA_EFFECTS_COMMAND_DISPATCH_BUFFER_OFFSET);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glCheckError();

            gpu_utils::writeCommand(s_indirect_dispatch_update_command_buffer,
                                    s_grid_colliders_ssbo,
                                    COLLIDERS_COMMAND_DISPATCH_BUFFER_ID,
                                    BEAMS_LOCAL_SIZE_X);

            s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
            s_agents_deaths_ssbo.bind(NEW_AGENTS_BUFFER_BINDING);
            s_area_effects_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
            s_grid_colliders_ssbo.bind(PROJECTILES_ARRAY_BUFFER_BINDING);
            s_new_status_effects_ssbo.bind(STATUS_EFFECTS_ALIVE_IN_BUFFER_BINDING);
            s_combat_grid_ssbo.bind(COMBAT_GRID_BUFFER_BINDING);
            s_agent_modifiers_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
            s_damage_events_ssbo.bind(DAMAGE_EVENTS_BUFFER_BINDING);
            s_shaders.getShader(index_of<"CollideAreaEffect">()).setUniform("u_dt", dt);
            s_shaders.getShader(index_of<"CollideAreaEffect">()).use();
            glDispatchComputeIndirect(COLLIDERS_COMMAND_DISPATCH_BUFFER_OFFSET);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glCheckError();
            //! reset beam colliders for next frame
            s_grid_colliders_ssbo.setData(sizeof(uint32_t), &ZERO, 0);
        }

        {
            TimingsBlock b{g_timings, "Beams"};
            //!--------------//!
            //!----BEAMS-----//!
            //!--------------//!
            s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
            s_beams_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
            s_beams_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
            s_beam_instances_buffer.bind(SPRITES_ALIVE_IN_BUFFER_BINDING);
            s_combat_grid_ssbo.bind(COMBAT_GRID_BUFFER_BINDING);
            s_grid_colliders_ssbo.bind(PROJECTILES_ARRAY_BUFFER_BINDING);
            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, render::s_map_ssbo);
            s_shaders.getShader(index_of<"UpdateBeam">()).setUniform("u_dt", dt);
            s_shaders.getShader(index_of<"UpdateBeam">()).use();
            glDispatchComputeIndirect(BEAMS_COMMAND_DISPATCH_BUFFER_OFFSET);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glCheckError();

            gpu_utils::writeCommand(s_indirect_dispatch_update_command_buffer,
                                    s_grid_colliders_ssbo,
                                    COLLIDERS_COMMAND_DISPATCH_BUFFER_ID,
                                    BEAMS_LOCAL_SIZE_X);

            s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
            s_agents_deaths_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
            s_agent_modifiers_ssbo.bind(NEW_AGENTS_BUFFER_BINDING);
            s_beams_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
            s_new_status_effects_ssbo.bind(STATUS_EFFECTS_ALIVE_IN_BUFFER_BINDING);
            s_grid_colliders_ssbo.bind(PROJECTILES_ARRAY_BUFFER_BINDING);
            s_combat_grid_ssbo.bind(COMBAT_GRID_BUFFER_BINDING);
            s_damage_events_ssbo.bind(DAMAGE_EVENTS_BUFFER_BINDING);
            s_shaders.getShader(index_of<"CollideBeam">()).setUniform("u_dt", dt);
            s_shaders.getShader(index_of<"CollideBeam">()).use();
            glDispatchComputeIndirect(COLLIDERS_COMMAND_DISPATCH_BUFFER_OFFSET);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glCheckError();
        }

        //! reset beam colliders for next frame
        s_grid_colliders_ssbo.setData(sizeof(uint32_t), &ZERO, 0);
    }
    void postupdateAreaEffects(float dt)
    {
        gpu_utils::writeCommand(s_indirect_dispatch_update_command_buffer,
                                s_new_area_effects_ssbo,
                                NEW_AREA_EFFECTS_COMMAND_DISPATCH_BUFFER_ID,
                                1);

        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_agent_modifiers_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
        s_area_effects_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_new_area_effects_ssbo.bind(NEW_AREA_EFFECTS_BUFFER_BINDING);
        s_new_status_effects_ssbo.bind(NEW_AGENTS_BUFFER_BINDING);
        s_combat_grid_ssbo.bind(COMBAT_GRID_BUFFER_BINDING);
        s_shaders.getShader(index_of<"SpawnAreaEffect">()).use();
        glDispatchComputeIndirect(NEW_AREA_EFFECTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        s_agent_modifiers_ssbo.unbind();

        s_area_effects_alive_in_ssbo.unbind();
        s_area_effects_alive_out_ssbo.unbind();
    }

    void updateStatusEffects(float dt)
    {
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());

        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_damage_events_ssbo.bind(DAMAGE_EVENTS_BUFFER_BINDING);
        s_agent_modifiers_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
        s_agent_bases_ubo.bind(AGENT_BASES_UNIFORM_BINDING);
        s_status_effects_free_ids_ssbo.bind(PROJECTILES_ARRAY_BUFFER_BINDING);
        s_status_effects_array_ssbo.bind(STATUS_EFFECTS_ARRAY_BUFFER_BINDING);
        s_status_effects_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_shaders.getShader(index_of<"UpdateStatusEffect">()).setUniform("u_dt", dt);
        s_shaders.getShader(index_of<"UpdateStatusEffect">()).use();
        glDispatchComputeIndirect(STATUS_EFFECTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
        s_agent_modifiers_ssbo.unbind();

        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_status_effects_array_ssbo.bind(STATUS_EFFECTS_ARRAY_BUFFER_BINDING);
        s_status_effects_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        particles::s_particles_out_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
        particles::s_particle_owners_ubo.bind(PARTICLE_DEFINITIONS_UNIFORM_BINDING);
        s_shaders.getShader(index_of<"DrawStatusEffect">()).setUniform("u_dt", dt);
        s_shaders.getShader(index_of<"DrawStatusEffect">()).setUniform("u_time", (float)g_time);
        s_shaders.getShader(index_of<"DrawStatusEffect">()).use();
        glDispatchComputeIndirect(STATUS_EFFECTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
        s_agent_modifiers_ssbo.unbind();
        s_upgrades_ubo.bind(UPGRADES_UNIFORM_BINDING);
    }

    void postupdateStatusEffects(float dt)
    {
        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_agent_modifiers_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
        s_status_effects_free_ids_ssbo.bind(PROJECTILES_ARRAY_BUFFER_BINDING);
        s_status_effects_array_ssbo.bind(STATUS_EFFECTS_ARRAY_BUFFER_BINDING);
        s_status_effects_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_status_effects_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_shaders.getShader(index_of<"ConstructStatusEffectList">()).use();
        glDispatchComputeIndirect(STATUS_EFFECTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        s_agent_modifiers_ssbo.unbind();
        glCheckError();

        gpu_utils::writeCommand(s_indirect_dispatch_update_command_buffer,
                                s_new_status_effects_ssbo,
                                NEW_STATUS_EFFECTS_COMMAND_DISPATCH_BUFFER_ID,
                                1);
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());

        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_agent_modifiers_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
        s_status_effects_array_ssbo.bind(STATUS_EFFECTS_ARRAY_BUFFER_BINDING);
        s_new_status_effects_ssbo.bind(STATUS_EFFECTS_ALIVE_IN_BUFFER_BINDING);
        s_filtered_new_status_effects_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_shaders.getShader(index_of<"FilterNewStatusEffects">()).use();
        glDispatchComputeIndirect(NEW_STATUS_EFFECTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glCheckError();
        s_agent_modifiers_ssbo.unbind();

        gpu_utils::writeCommand(s_indirect_dispatch_update_command_buffer,
                                s_filtered_new_status_effects_ssbo,
                                NEW_STATUS_EFFECTS_COMMAND_DISPATCH_BUFFER_ID,
                                1);
        glCheckError();

        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_agent_modifiers_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
        s_status_effects_free_ids_ssbo.bind(PROJECTILES_ARRAY_BUFFER_BINDING);
        s_status_effects_array_ssbo.bind(STATUS_EFFECTS_ARRAY_BUFFER_BINDING);
        s_status_effects_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_filtered_new_status_effects_ssbo.bind(STATUS_EFFECTS_ALIVE_IN_BUFFER_BINDING);
        particles::s_new_particle_spawners.bind(PARTICLE_SPAWNERS_IN_BUFFER_BINDING);
        s_shaders.getShader(index_of<"SpawnStatusEffects">()).use();
        glDispatchComputeIndirect(NEW_STATUS_EFFECTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        s_agent_modifiers_ssbo.unbind();
        glCheckError();
        s_new_status_effects_ssbo.bind(STATUS_EFFECTS_ALIVE_IN_BUFFER_BINDING);
        s_new_status_effects_ssbo.setData(4, &ZERO, 0);
        s_filtered_new_status_effects_ssbo.bind(STATUS_EFFECTS_ALIVE_IN_BUFFER_BINDING);
        s_filtered_new_status_effects_ssbo.setData(4, &ZERO, 0);
        nvtx3::pop_range();
    }

    void preupdateChains(float dt)
    {
        gpu_utils::writeCommand(s_indirect_dispatch_update_command_buffer,
                                s_chains_alive_in_ssbo,
                                CHAINS_COMMAND_DISPATCH_BUFFER_ID,
                                1);
        s_chains_alive_out_ssbo.bind();
        s_chains_alive_out_ssbo.setData(4, &ZERO, 0);
    }
    void updateChains(float dt)
    {
        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_damage_events_ssbo.bind(DAMAGE_EVENTS_BUFFER_BINDING);
        s_agent_modifiers_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
        s_new_area_effects_ssbo.bind(NEW_AREA_EFFECTS_BUFFER_BINDING);
        s_new_status_effects_ssbo.bind(STATUS_EFFECTS_ALIVE_IN_BUFFER_BINDING);
        s_chains_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_chains_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_beam_instances_buffer.bind(NEW_AGENTS_BUFFER_BINDING);
        s_combat_grid_ssbo.bind(COMBAT_GRID_BUFFER_BINDING);
        s_shaders.getShader(index_of<"UpdateChain">()).setUniform("u_dt", dt);
        s_shaders.getShader(index_of<"UpdateChain">()).use();
        glDispatchComputeIndirect(CHAINS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
    }
    void postupdateChains(float dt)
    {
        swapBuffers(s_chains_alive_in_ssbo, s_chains_alive_out_ssbo);

        gpu_utils::writeCommand(s_indirect_dispatch_update_command_buffer,
                                s_chains_alive_in_ssbo,
                                CHAINS_COMMAND_DISPATCH_BUFFER_ID,
                                1);
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());

        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_chains_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_chains_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_chains_alive_out_ssbo.setData(sizeof(uint32_t), &ZERO, 0);
        s_shaders.getShader(index_of<"KillChain">()).use();
        glDispatchComputeIndirect(CHAINS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
    }

    void preupdateSprites(float dt)
    {
        s_sprite_comps_alive_out_ssbo.bind(SPRITES_ALIVE_IN_BUFFER_BINDING);
        s_sprite_comps_alive_out_ssbo.setData(4, &ZERO, 0);
    }

    void updateSprites(float dt)
    {
        glCheckError();
        nvtx3::push_range("Update Sprites");
        gpu_utils::writeCommand(s_indirect_dispatch_update_command_buffer,
                                s_sprite_comps_alive_in_ssbo,
                                SPRITES_COMMAND_DISPATCH_BUFFER_ID,
                                SPRITES_LOCAL_SIZE_X);

        //! bind the command dispatch buffer containing alive counts
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());
        glCheckError();
        //! zero the draw command buffer
        s_indirect_draw_command_buffer.bind(GlBufferType::SSBO, AGENT_DRAW_DISPATCH_BUFFER_BINDING);
        s_indirect_draw_command_buffer.setData(4,
                                               &ZERO,
                                               SPRITES_DRAW_DISPATCH_BUFFER_OFFSET + offsetof(DrawDispatchCommand, instance_count));
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();

        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_sprite_comps_array_ssbo.bind(SPRITE_COMPS_ARRAY_BUFFER_BINDING);
        s_sprite_comps_alive_in_ssbo.bind(SPRITES_ALIVE_IN_BUFFER_BINDING);
        s_sprite_comps_alive_out_ssbo.bind(SPRITES_ALIVE_OUT_BUFFER_BINDING);
        s_shaders.getShader(index_of<"UpdateSprite">()).setUniform("u_dt", dt);
        s_shaders.getShader(index_of<"UpdateSprite">()).use();
        glDispatchComputeIndirect(SPRITES_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
        nvtx3::pop_range();

        s_indirect_dispatch_update_command_buffer.setData(4,
                                                          &ZERO,
                                                          SPRITES_COMMAND_DISPATCH_BUFFER_OFFSET + offsetof(ComputeDispatchCommand, x));
    }
    void postupdateSprites(float dt)
    {
        // countingSort(s_sprite_comps_alive_out_ssbo, s_sprite_comps_alive_in_ssbo);
    }

    void preupdateAgents(float dt)
    {
        //! spawn new agents
        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);

        //! update new agents buffer with data from CPU
        s_new_agents_ssbo.bind(NEW_AGENTS_BUFFER_BINDING);
        s_new_agents_ssbo.setData(16 + s_new_agents_gpu_data.count * sizeof(AgentGPU),
                                  &s_new_agents_gpu_data,
                                  0);
        s_new_agents_gpu_data.count = 0;

        //! update command buffers --> shaders will be called alive_in_count times
        gpu_utils::writeDrawCommand(s_indirect_draw_command_buffer,
                                    s_alive_in_ssbo,
                                    AGENTS_DRAW_DISPATCH_BUFFER_ID);
        gpu_utils::writeCommand(s_indirect_dispatch_update_command_buffer,
                                s_alive_in_ssbo,
                                AGENTS_COMMAND_DISPATCH_BUFFER_ID,
                                AGENTS_LOCAL_SIZE_X);
        gpu_utils::writeCommand(s_indirect_dispatch_update_command_buffer,
                                s_simulated_agents_alive_in_ssbo,
                                SIMULATION_AGENTS_COMMAND_DISPATCH_BUFFER_ID,
                                AGENTS_LOCAL_SIZE_X);
        gpu_utils::writeCommand(s_indirect_dispatch_update_command_buffer,
                                s_swarm_agents_alive_in_ssbo,
                                SWARM_AGENTS_COMMAND_DISPATCH_BUFFER_ID,
                                AGENTS_LOCAL_SIZE_X);
        //! zero the out buffer
        s_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_alive_out_ssbo.setData(4, &ZERO, 0);
        s_swarm_agents_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_swarm_agents_alive_out_ssbo.setData(4, &ZERO, 0);
        s_simulated_agents_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_simulated_agents_alive_out_ssbo.setData(4, &ZERO, 0);

        //! bind the command dispatch buffer containing alive agents count
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());

        //! zero the collision grid
        s_agents_collision_grid_ssbo.bind(0);
        s_shaders.getShader(index_of<"ZeroGrid">()).use();
        glDispatchCompute(s_collision_grid_size.x * s_collision_grid_size.y / 64, 1, 1);
        //! zero the combat grid
        s_combat_grid_ssbo.bind(COMBAT_GRID_BUFFER_BINDING);
        s_shaders.getShader(index_of<"ZeroCombatGrid">()).use();
        glDispatchCompute(s_combat_grid_size.x * s_combat_grid_size.y / 64, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

        //! populate search grid
        s_search_grid_ssbo.bind(0);
        s_search_grid_results_ssbo.bind(1);
        s_shaders.getShader(index_of<"SearchGridClear">()).use();
        glDispatchCompute(s_combat_grid_size.x / SEARCH_GRID_LOCAL_SIZE_XY, s_combat_grid_size.y / SEARCH_GRID_LOCAL_SIZE_XY, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_search_grid_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
        s_shaders.getShader(index_of<"SearchGridUpdate">()).use();
        glDispatchComputeIndirect(AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_search_grid_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
        s_search_grid_results_ssbo.bind(PROJECTILES_ARRAY_BUFFER_BINDING);
        s_shaders.getShader(index_of<"SearchGridPopulate">()).use();
        glDispatchComputeIndirect(AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, render::s_map_ssbo);

        //! Agents Distribute on Grid (all agents are distributed on the grid)
        PUSH_DEBUG_LITERAL_GL(0, "Distribute On Grid")
        nvtx3::push_range("Distribute On Grid");
        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_combat_grid_ssbo.bind(COMBAT_GRID_BUFFER_BINDING);
        s_shaders.getShader(index_of<"DistributeOnGrid">()).use();
        glDispatchComputeIndirect(AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
        nvtx3::pop_range();
        POP_DEBUG_GL();

        s_agent_modifiers_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
        s_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_shaders.getShader(index_of<"ResetStatusEffectList">()).use();
        glDispatchComputeIndirect(AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
        s_agent_modifiers_ssbo.unbind();

        PUSH_DEBUG_LITERAL_GL(0, "Clear Agent Modifiers");
        s_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_agent_modifiers_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
        s_shaders.getShader(index_of<"ClearAgentModifiers">()).use();
        glDispatchComputeIndirect(AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        s_agent_modifiers_ssbo.unbind();
        glCheckError();
        POP_DEBUG_GL();
    }

    void updateAgents(float dt)
    {
        //! bind the command dispatch buffer containing alive agents count
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());

        //! apply modifiers
        PUSH_DEBUG_LITERAL_GL(0, "Apply agent Modifiers");
        nvtx3::push_range("Apply Modifiers");
        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_agent_bases_ubo.bind(AGENT_BASES_UNIFORM_BINDING);
        s_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_agent_modifiers_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
        s_agent_bases_ubo.bind(AGENT_BASES_UNIFORM_BINDING);
        s_shaders.getShader(index_of<"ApplyAgentModifiers">()).setUniform("u_dt", dt);
        s_shaders.getShader(index_of<"ApplyAgentModifiers">()).use();
        glDispatchComputeIndirect(AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        s_agent_modifiers_ssbo.unbind();
        glCheckError();
        nvtx3::pop_range();
        POP_DEBUG_GL();

        {
            TimingsBlock block{g_timings, "Find Target"};
            //! update targets of agents
            PUSH_DEBUG_LITERAL_GL(0, "Target Search");
            nvtx3::push_range("Find Targets");
            s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
            s_swarm_agents_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
            s_combat_grid_ssbo.bind(COMBAT_GRID_BUFFER_BINDING);
            s_agents_deaths_ssbo.bind(NEW_AGENTS_BUFFER_BINDING);
            s_search_grid_results_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
            s_shaders.getShader(index_of<"FindTarget">()).use();
            glDispatchComputeIndirect(SWARM_AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glCheckError();
            nvtx3::pop_range();
            POP_DEBUG_GL();
        }

        {
            TimingsBlock block{g_timings, "Update Enemies"};
            //! Agents Update Step
            PUSH_DEBUG_LITERAL_GL(0, "Simulation Step")
            nvtx3::push_range("Update Step");
            pathfinding::getPathfindingGridBuffer().bind(PATHFINDING_GRID_BUFFER_BINDING);
            pathfinding::getPathfindingGridDimensionUniform().bind(BFS_GRID_DIMENSIONS_UNIFORM_BINDING);
            s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
            s_agents_deaths_ssbo.bind(NEW_AREA_EFFECTS_BUFFER_BINDING);
            s_swarm_agents_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
            s_new_projectiles_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
            s_status_effects_array_ssbo.bind(STATUS_EFFECTS_ARRAY_BUFFER_BINDING);
            s_damage_events_ssbo.bind(DAMAGE_EVENTS_BUFFER_BINDING);
            s_shaders.getShader(index_of<"UpdateAgentsSimple">()).setUniform("u_slow", s_simulation_properties.m_slow);
            s_shaders.getShader(index_of<"UpdateAgentsSimple">()).setUniform("u_dt", dt);
            s_shaders.getShader(index_of<"UpdateAgentsSimple">()).use();
            glDispatchComputeIndirect(SWARM_AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glCheckError();
            nvtx3::pop_range();
            POP_DEBUG_GL();
        }

        simulateAgents(dt);
    }

    void postupdateAgents(float dt)
    {
        //! bind the command dispatch buffer containing alive agents count
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());

        {
            TimingsBlock timings2{g_timings, "Damage Events"};
            gpu_utils::writeCommand(s_indirect_dispatch_update_command_buffer,
                                    s_damage_events_ssbo,
                                    DAMAGE_EVENTS_COMMAND_DISPATCH_BUFFER_ID,
                                    1);

            PUSH_DEBUG_LITERAL_GL(0, "Parse Damage Events");
            s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
            s_damage_events_ssbo.bind(DAMAGE_EVENTS_BUFFER_BINDING);
            s_unit_stats_ssbo.bind(PROJECTILES_ARRAY_BUFFER_BINDING);
            s_agent_modifiers_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
            s_agents_deaths_ssbo.bind(NEW_AGENTS_BUFFER_BINDING);
            s_agent_bases_ubo.bind(AGENT_BASES_UNIFORM_BINDING);
            glCheckError();
            s_shaders.getShader(index_of<"ParseDamageEvents">()).use();
            glDispatchComputeIndirect(DAMAGE_EVENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            s_damage_events_ssbo.setData(sizeof(ZERO), &ZERO, 0);
            glCheckError();
            POP_DEBUG_GL();

            PUSH_DEBUG_LITERAL_GL(0, "Apply Health Modifiers");
            s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
            s_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
            s_agents_deaths_ssbo.bind(NEW_AGENTS_BUFFER_BINDING);
            s_agent_modifiers_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
            s_agent_bases_ubo.bind(AGENT_BASES_UNIFORM_BINDING);
            s_radial_area_effects_alive_out_ssbo.bind(PROJECTILES_ARRAY_BUFFER_BINDING);
            s_shaders.getShader(index_of<"ApplyHealthModifiers">()).setUniform("u_dt", dt);
            s_shaders.getShader(index_of<"ApplyHealthModifiers">()).use();
            glDispatchComputeIndirect(AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glCheckError();
            POP_DEBUG_GL();
        }

        {
            TimingsBlock timings2{g_timings, "Kill Agents"};

            //! Agents Death
            PUSH_DEBUG_LITERAL_GL(0, "Kill Agents");
            nvtx3::push_range("Kill Agents");
            s_agents_free_ids_ssbo.bind(PROJECTILES_ARRAY_BUFFER_BINDING);
            s_agents_deaths_ssbo.bind(NEW_AREA_EFFECTS_BUFFER_BINDING);
            s_agent_modifiers_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
            s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
            s_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
            s_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
            s_new_agents_ssbo.bind(NEW_AGENTS_BUFFER_BINDING);
            particles::s_new_particle_spawners.bind(PARTICLE_SPAWNERS_IN_BUFFER_BINDING);
            s_shaders.getShader(index_of<"KillAgents">()).use();
            glDispatchComputeIndirect(AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glCheckError();
            nvtx3::pop_range();
            POP_DEBUG_GL();

            PUSH_DEBUG_LITERAL_GL(0, "Kill Simulated Agents")
            nvtx3::push_range("Kill Simulated Agents");
            s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
            s_simulated_agents_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
            s_simulated_agents_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
            s_shaders.getShader(index_of<"KillSimulatedAgents">()).use();
            glDispatchComputeIndirect(SIMULATION_AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            s_agents_deaths_ssbo.bind(NEW_AREA_EFFECTS_BUFFER_BINDING);
            s_swarm_agents_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
            s_swarm_agents_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
            s_shaders.getShader(index_of<"KillSimulatedAgents">()).use();
            glDispatchComputeIndirect(SWARM_AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glCheckError();
            nvtx3::pop_range();
            POP_DEBUG_GL();

            glCopyNamedBufferSubData(s_new_agents_ssbo.getHandle(),
                                     s_indirect_dispatch_update_command_buffer.getHandle(), 0,
                                     NEW_AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET + offsetof(ComputeDispatchCommand, x),
                                     4);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_COMMAND_BARRIER_BIT);
            s_agents_deaths_ssbo.bind(NEW_AREA_EFFECTS_BUFFER_BINDING);
            s_agents_free_ids_ssbo.bind(PROJECTILES_ARRAY_BUFFER_BINDING);
            s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
            s_sprite_comps_array_ssbo.bind(SPRITE_COMPS_ARRAY_BUFFER_BINDING);
            s_sprite_comps_alive_out_ssbo.bind(SPRITES_ALIVE_OUT_BUFFER_BINDING);
            s_new_agents_ssbo.bind(NEW_AGENTS_BUFFER_BINDING);
            s_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
            s_simulated_agents_alive_out_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
            s_swarm_agents_alive_out_ssbo.bind(SPRITES_ALIVE_IN_BUFFER_BINDING);
            s_shaders.getShader(index_of<"SpawnAgents">()).use();
            glDispatchComputeIndirect(NEW_AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glCheckError();

            //! fix the count in agents array to the one actually added
            glCopyNamedBufferSubData(s_alive_out_ssbo.getHandle(), s_agents_array_ssbo.getHandle(), 0, 4, 4);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glCheckError();
        }

#if defined SORTED_IDS && SORTED_IDS == 1
        //! sort alive_out_ssbo because it contains the new indices
        countingSort(s_simulated_agents_alive_out_ssbo, s_simulated_agents_alive_in_ssbo);
        countingSort(s_alive_out_ssbo, s_alive_in_ssbo);
        countingSort(s_swarm_agents_alive_out_ssbo, s_swarm_agents_alive_in_ssbo);
#endif
    }

    void preupdateLights(float dt)
    {
        //! zero alive_out buffer
        s_lights_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_lights_alive_out_ssbo.setData(4, &ZERO, 0);
        s_new_lights_ssbo.bind(NEW_LIGHTS_BUFFER_BINDING);
        s_new_lights_ssbo.setData(4, &ZERO, 0);
        //! update new_lights buffer with data from CPU
        // s_new_lights_ssbo.bind(NEW_LIGHTS_BUFFER_BINDING);
        // s_new_lights_ssbo.setData(16 + s_new_lights_gpu_data.count * sizeof(NewSpawnersGPU::Data),
        //                             &s_new_lights_gpu_data,
        //                             0);

        //! update command buffers --> shaders will be called alive_in_count times
        s_lights_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        gpu_utils::writeCommand(s_indirect_dispatch_update_command_buffer,
                                s_lights_alive_in_ssbo,
                                LIGHTS_COMMAND_DISPATCH_BUFFER_ID,
                                1);
    }
    void updateLights(float dt)
    {
        //! bind the command dispatch buffer containing alive agents count
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());

        //! Agents Update Step
        nvtx3::push_range("Update Lights");
        s_lights_array_ssbo.bind(LIGHTS_ARRAY_BUFFER_BINDING);
        s_lights_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_lights_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_shaders.getShader(index_of<"UpdateLights">()).setUniform("u_dt", dt);
        s_shaders.getShader(index_of<"UpdateLights">()).use();
        glDispatchComputeIndirect(LIGHTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
        nvtx3::pop_range();
    }
    void postupdateLights(float dt)
    {
        gpu_utils::writeCommand(s_indirect_dispatch_update_command_buffer,
                                s_new_lights_ssbo,
                                NEW_LIGHTS_COMMAND_DISPATCH_BUFFER_ID,
                                1);
        s_new_lights_ssbo.bind(NEW_LIGHTS_BUFFER_BINDING);
        s_lights_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_lights_array_ssbo.bind(LIGHTS_ARRAY_BUFFER_BINDING);
        s_shaders.getShader(index_of<"SpawnLights">()).use();
        glDispatchComputeIndirect(NEW_LIGHTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
    }

    void preupdateSpawners(float dt)
    {
        //! zero alive_out buffer
        s_spawners_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_spawners_alive_out_ssbo.setData(4, &ZERO, 0);
        s_spawner_agent_links_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_spawner_agent_links_alive_out_ssbo.setData(4, &ZERO, 0);
        //! update new_spawners buffer with data from CPU
        s_new_spawners_ssbo.bind(NEW_SPAWNERS_BUFFER_BINDING);
        s_new_spawners_ssbo.setData(16 + s_new_spawners_components_gpu_data.count * sizeof(SpawnerGPU),
                                    &s_new_spawners_components_gpu_data,
                                    0);

        //! update command buffers --> shaders will be called alive_in_count times
        gpu_utils::writeCommand(s_indirect_dispatch_update_command_buffer,
                                s_spawners_alive_in_ssbo,
                                SPAWNERS_COMMAND_DISPATCH_BUFFER_ID,
                                1);
        gpu_utils::writeCommand(s_indirect_dispatch_update_command_buffer,
                                s_spawner_agent_links_alive_in_ssbo,
                                SPAWNER_AGENT_LINKS_COMMAND_DISPATCH_BUFFER_ID,
                                1);

        //! bind the command dispatch buffer containing alive agents count
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());
    }
    void updateSpawners(float dt)
    {
        gpu_utils::writeCommand(s_indirect_dispatch_update_command_buffer,
                                s_spawner_agent_links_alive_in_ssbo,
                                SPAWNER_AGENT_LINKS_COMMAND_DISPATCH_BUFFER_ID,
                                1);

        //! bind the command dispatch buffer containing alive agents count
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());

        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_spawners_array_ssbo.bind(SPAWNERS_ARRAY_BUFFER_BINDING);
        s_spawner_agent_links_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_spawner_agent_links_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_shaders.getShader(index_of<"UpdateSpawnerAgentLinks">()).use();
        glDispatchComputeIndirect(SPAWNER_AGENT_LINKS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_spawners_array_ssbo.bind(SPAWNERS_ARRAY_BUFFER_BINDING);
        s_spawners_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_combat_grid_ssbo.bind(COMBAT_GRID_BUFFER_BINDING);
        s_shaders.getShader(index_of<"ActivateSpawners">()).setUniform("u_dt", dt);
        s_shaders.getShader(index_of<"ActivateSpawners">()).use();
        glDispatchComputeIndirect(SPAWNERS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

        //! Agents Update Step
        nvtx3::push_range("Update Spawners");
        s_agents_free_ids_ssbo.bind(PROJECTILES_ARRAY_BUFFER_BINDING);
        s_agents_deaths_ssbo.bind(NEW_LIGHTS_BUFFER_BINDING);
        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_spawners_array_ssbo.bind(SPAWNERS_ARRAY_BUFFER_BINDING);
        s_spawners_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_spawners_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_spawner_agent_links_alive_out_ssbo.bind(SPRITES_ALIVE_IN_BUFFER_BINDING);
        s_simulated_agents_alive_out_ssbo.bind(NEW_AGENTS_BUFFER_BINDING);
        s_swarm_agents_alive_out_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
        s_alive_out_ssbo.bind(SPRITE_COMPS_ARRAY_BUFFER_BINDING);
        s_agent_bases_ubo.bind(AGENT_BASES_UNIFORM_BINDING);
        s_shaders.getShader(index_of<"UpdateSpawners">()).setUniform("u_dt", dt);
        s_shaders.getShader(index_of<"UpdateSpawners">()).use();
        glDispatchComputeIndirect(SPAWNERS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
        nvtx3::pop_range();
    }
    void postupdateSpawners(float dt)
    {
        s_agents_deaths_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_unit_to_agents_ssbo.bind(NEW_AGENTS_BUFFER_BINDING);
        s_new_spawners_ssbo.bind(NEW_SPAWNERS_BUFFER_BINDING);
        s_spawners_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_alive_out_ssbo.bind(ALIVE_IN_BUFFER_BINDING);

        s_new_spawner_agent_ubo.bind(NEW_SPAWNER_UNIFORM_BINDING);
        for (std::size_t spawner_id = 0; spawner_id < s_new_spawners_agent_gpu_data_count; ++spawner_id)
        {
            s_new_spawner_agent_ubo.setData(sizeof(NewSpawnerAgentGPU), &s_new_spawners_agent_gpu_data.at(spawner_id), 0u);
            s_shaders.getShader(index_of<"SpawnSpawners">()).use();
            glDispatchCompute(1, 1, 1);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        }
        //! spawners are never updated from GPU (for now at least so we know exactly here how many will be spawned)
        s_new_spawners_components_gpu_data.count = 0;
        s_new_spawners_agent_gpu_data_count = 0;
        glCheckError();
    }

    void preupdateTowers(float dt)
    {
        //! zero alive_out buffer
        s_towers_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_towers_alive_out_ssbo.setData(
            4,
            &ZERO,
            0);
        //! update new_towers buffer with data from CPU
        s_new_towers_ssbo.bind(NEW_AGENTS_BUFFER_BINDING);
        s_new_towers_ssbo.setData(16 + s_new_towers_gpu_data.count * sizeof(NewTowersGPU::NewTowerData),
                                  &s_new_towers_gpu_data,
                                  0);

        //! update command buffers --> shaders will be called alive_in_count times
        gpu_utils::writeDrawCommand(s_indirect_draw_command_buffer,
                                    s_towers_alive_in_ssbo,
                                    TOWERS_DRAW_DISPATCH_BUFFER_ID);
        gpu_utils::writeCommand(s_indirect_dispatch_update_command_buffer,
                                s_towers_alive_in_ssbo,
                                TOWERS_COMMAND_DISPATCH_BUFFER_ID,
                                1);

        //! bind the command dispatch buffer containing alive agents count
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());
    }
    void updateTowers(float dt)
    {
        //! bind the command dispatch buffer containing alive agents count
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());
        glCheckError();

        {

            PUSH_DEBUG_LITERAL_GL(0, "Update Towers");
            nvtx3::push_range("Update Towers");
            s_chains_alive_out_ssbo.bind(SPRITES_ALIVE_OUT_BUFFER_BINDING);
            s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
            s_towers_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
            s_units_array_ssbo.bind(UNITS_ARRAY_BUFFER_BINDING);
            s_combat_grid_ssbo.bind(COMBAT_GRID_BUFFER_BINDING);
            s_beams_alive_out_ssbo.bind(NEW_AGENTS_BUFFER_BINDING);
            s_new_projectiles_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
            s_new_area_effects_ssbo.bind(NEW_AREA_EFFECTS_BUFFER_BINDING);
            s_radial_area_effects_alive_out_ssbo.bind(PROJECTILES_ARRAY_BUFFER_BINDING);
            particles::s_new_particle_spawners.bind(PARTICLE_SPAWNERS_IN_BUFFER_BINDING);
            s_upgrades_ubo.bind(UPGRADES_UNIFORM_BINDING);
            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, render::s_map_ssbo);
            s_shaders.getShader(index_of<"UpdateTowers">()).setUniform("u_time", (float)g_time);
            s_shaders.getShader(index_of<"UpdateTowers">()).setUniform("u_dt", dt);
            s_shaders.getShader(index_of<"UpdateTowers">()).use();
            glDispatchComputeIndirect(TOWERS_COMMAND_DISPATCH_BUFFER_OFFSET);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glCheckError();
            nvtx3::pop_range();
            POP_DEBUG_GL();
        }
    }
    void postupdateTowers(float dt)
    {

        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_agents_deaths_ssbo.bind(NEW_AREA_EFFECTS_BUFFER_BINDING);
        s_towers_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_towers_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        particles::s_new_particle_spawners.bind(PARTICLE_SPAWNERS_IN_BUFFER_BINDING);
        s_indirect_dispatch_update_command_buffer.bind(GlBufferType::SSBO, AGENT_COMMAND_DISPATCH_BUFFER_BINDING);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, render::s_map_ssbo);
        s_shaders.getShader(index_of<"KillTowers">()).use();
        glDispatchComputeIndirect(TOWERS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();

        s_agents_free_ids_ssbo.bind(PROJECTILES_ARRAY_BUFFER_BINDING);
        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_agents_deaths_ssbo.bind(SPRITES_ALIVE_IN_BUFFER_BINDING);
        s_towers_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_alive_out_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
        s_new_towers_ssbo.bind(NEW_AGENTS_BUFFER_BINDING);
        s_new_lights_ssbo.bind(NEW_LIGHTS_BUFFER_BINDING);
        s_unit_to_agents_ssbo.bind(UNITS_ARRAY_BUFFER_BINDING);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, render::s_map_ssbo);
        s_indirect_dispatch_update_command_buffer.bind(GlBufferType::SSBO, AGENT_COMMAND_DISPATCH_BUFFER_BINDING);
        s_shaders.getShader(index_of<"SpawnTowers">()).use();
        glDispatchCompute(s_new_towers_gpu_data.count, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        //! towers are never updated from GPU (for now at least so we know exactly here how many will be spawned)
        s_new_towers_gpu_data.count = 0;
        glCheckError();
    }

    void preupdateUnits(float dt)
    {
        //! zero alive_out buffer
        s_units_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_units_alive_out_ssbo.setData(
            4,
            &ZERO,
            0);
        //! update new units buffer with data from CPU
        s_new_units_ssbo.bind(NEW_AGENTS_BUFFER_BINDING);
        s_new_units_ssbo.setData(16 + s_new_units_gpu_data.count * sizeof(NewUnitGPU),
                                 &s_new_units_gpu_data,
                                 0);

        //! update command buffers
        gpu_utils::writeCommand(s_indirect_dispatch_update_command_buffer,
                                s_units_alive_in_ssbo,
                                UNITS_COMMAND_DISPATCH_BUFFER_ID,
                                1);

        //! stream data from CPU to GPU
        // +1 in max_count is because 0 index is reserved as NULL;
        s_units_array_ssbo.bind(UNITS_ARRAY_BUFFER_BINDING);
        s_units_array_ssbo.setData(sizeof(UnitSentToGpu) * (g_units.max_count + 1u), g_units.gpu.data(), 16);

        //! bind the command dispatch buffer containing alive agents count
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());
    }
    void updateUnits(float dt)
    {

        //! bind the command dispatch buffer containing alive agents count
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());

        //! Agents Update Step
        nvtx3::push_range("Update Units");
        s_upgrades_ubo.bind(UPGRADES_UNIFORM_BINDING);
        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_units_array_ssbo.bind(UNITS_ARRAY_BUFFER_BINDING);
        s_draw_shape_instances_buffer.bind(ALIVE_OUT_BUFFER_BINDING);
        s_chains_alive_out_ssbo.bind(SPRITES_ALIVE_OUT_BUFFER_BINDING);
        s_units_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_new_projectiles_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
        s_beams_alive_out_ssbo.bind(NEW_AGENTS_BUFFER_BINDING);
        s_new_area_effects_ssbo.bind(NEW_AREA_EFFECTS_BUFFER_BINDING);
        particles::s_new_particle_spawners.bind(PARTICLE_SPAWNERS_IN_BUFFER_BINDING);
        s_shaders.getShader(index_of<"UpdateUnits">()).setUniform("u_time", (float)g_time);
        s_shaders.getShader(index_of<"UpdateUnits">()).setUniform("u_dt", dt);
        s_shaders.getShader(index_of<"UpdateUnits">()).use();
        glDispatchComputeIndirect(UNITS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
        nvtx3::pop_range();
    }
    void postupdateUnits(float dt)
    {
        nvtx3::push_range("Post Update Units");
        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_agents_deaths_ssbo.bind(NEW_AREA_EFFECTS_BUFFER_BINDING);
        s_units_array_ssbo.bind(UNITS_ARRAY_BUFFER_BINDING);
        s_units_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_units_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_unit_to_agents_ssbo.bind(SPRITE_COMPS_ARRAY_BUFFER_BINDING);
        particles::s_new_particle_spawners.bind(PARTICLE_SPAWNERS_IN_BUFFER_BINDING);
        s_shaders.getShader(index_of<"KillUnits">()).setUniform("u_dt", dt);
        s_shaders.getShader(index_of<"KillUnits">()).use();
        glDispatchComputeIndirect(UNITS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
        nvtx3::pop_range();

        s_agents_free_ids_ssbo.bind(PROJECTILES_ARRAY_BUFFER_BINDING);
        s_agents_deaths_ssbo.bind(SPRITES_ALIVE_IN_BUFFER_BINDING);
        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_units_array_ssbo.bind(UNITS_ARRAY_BUFFER_BINDING);
        s_unit_to_agents_ssbo.bind(LIGHTS_ARRAY_BUFFER_BINDING);
        s_units_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_simulated_agents_alive_out_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_alive_out_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
        s_new_units_ssbo.bind(NEW_AGENTS_BUFFER_BINDING);
        s_new_lights_ssbo.bind(NEW_LIGHTS_BUFFER_BINDING);
        s_shaders.getShader(index_of<"SpawnUnits">()).use();
        glDispatchCompute(s_new_units_gpu_data.count, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        //! units are never updated from GPU (for now at least so we know exactly here how many will be spawned)
        s_new_units_gpu_data.count = 0;
        glCheckError();
    }

    void preupdateProjectiles(float dt)
    {
        //! Projectiles Write Command
        s_alive_projectiles_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_alive_projectiles_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        gpu_utils::writeCommand(s_indirect_dispatch_update_command_buffer,
                                s_alive_projectiles_in_ssbo,
                                PROJECTILES_COMMAND_DISPATCH_BUFFER_ID,
                                PROJECTILES_LOCAL_SIZE_X);

        s_alive_projectiles_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_alive_projectiles_out_ssbo.setData(4, &ZERO, 0);

        //! send new projectiles from CPU to GPU
        s_new_projectiles_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
        s_new_projectiles_ssbo.setData(
            16 + s_new_projectiles_gpu_data.count * sizeof(ProjectileGPU),
            &s_new_projectiles_gpu_data,
            0);
        s_new_projectiles_gpu_data.count = 0;
    }

    void updateProjectiles(float dt)
    {
        nvtx3::push_range("Update Step Projectiles");
        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_agents_free_ids_ssbo.bind(SPRITES_ALIVE_IN_BUFFER_BINDING);
        s_agents_deaths_ssbo.bind(SPRITE_COMPS_ARRAY_BUFFER_BINDING);
        s_damage_events_ssbo.bind(DAMAGE_EVENTS_BUFFER_BINDING);
        s_agent_modifiers_ssbo.bind(NEW_AGENTS_BUFFER_BINDING);
        s_alive_projectiles_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_alive_projectiles_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_new_projectiles_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
        s_new_status_effects_ssbo.bind(STATUS_EFFECTS_ALIVE_IN_BUFFER_BINDING);
        s_radial_area_effects_alive_out_ssbo.bind(PROJECTILES_ARRAY_BUFFER_BINDING);
        s_combat_grid_ssbo.bind(COMBAT_GRID_BUFFER_BINDING);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, render::s_map_ssbo);
        glCheckError();
        s_shaders.getShader(index_of<"UpdateProjectiles">()).setUniform("u_dt", dt);
        s_shaders.getShader(index_of<"UpdateProjectiles">()).use();
        glDispatchComputeIndirect(PROJECTILES_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
        nvtx3::pop_range();
    }

    void postupdateProjectiles(float dt)
    {
        //! Spawn Projectiles that have been written to NEW_PROJECTILES buffer

        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());
        //! update the command buffer
        gpu_utils::writeCommand(s_indirect_dispatch_update_command_buffer,
                                s_new_projectiles_ssbo,
                                NEW_PROJECTILES_COMMAND_DISPATCH_BUFFER_ID,
                                1);
        //! spawn projectiles from GPU
        s_projectiles_array_ssbo.bind(PROJECTILES_ARRAY_BUFFER_BINDING);
        s_alive_projectiles_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_new_projectiles_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
        s_radial_area_effects_alive_out_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_agents_free_ids_ssbo.bind(NEW_AGENTS_BUFFER_BINDING);
        s_shaders.getShader(index_of<"SpawnProjectiles">()).use();
        glDispatchComputeIndirect(NEW_PROJECTILES_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
    }

    void drawWorld(float dt)
    {
        {
            TimingsBlock block{g_timings, "Draw Swarmers"};

            glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());
            PUSH_DEBUG_LITERAL_GL(0, "Draw Agents");
            s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
            s_swarm_agents_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
            s_draw_shape_instances_buffer.bind(ALIVE_OUT_BUFFER_BINDING);
            s_agent_modifiers_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
            s_shaders.getShader(index_of<"DrawSwarmAgents">()).setUniform("u_time", (float)g_time);
            s_shaders.getShader(index_of<"DrawSwarmAgents">()).setUniform("u_dt", dt);
            s_shaders.getShader(index_of<"DrawSwarmAgents">()).setUniform("u_view_projection", s_view_mat);
            s_shaders.getShader(index_of<"DrawSwarmAgents">()).use();
            glDispatchComputeIndirect(SWARM_AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glCheckError();
            POP_DEBUG_GL();
        }

        PUSH_DEBUG_LITERAL_GL(0, "Draw Towers");
        nvtx3::push_range("Draw Towers");
        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_towers_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_units_array_ssbo.bind(UNITS_ARRAY_BUFFER_BINDING);
        s_tri_instances_buffer.bind(SPRITES_ALIVE_IN_BUFFER_BINDING);
        s_gun_tower_instances_buffer.bind(SPRITES_ALIVE_OUT_BUFFER_BINDING);
        s_rounded_rect_instances_buffer.bind(NEW_PROJECTILES_BUFFER_BINDING);
        s_beam_instances_buffer.bind(NEW_AGENTS_BUFFER_BINDING);
        s_draw_shape_instances_buffer.bind(NEW_AREA_EFFECTS_BUFFER_BINDING);
        particles::s_new_particle_spawners.bind(PARTICLE_SPAWNERS_IN_BUFFER_BINDING);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, render::s_map_ssbo);
        s_shaders.getShader(index_of<"DrawTowers">()).setUniform("u_time", (float)g_time);
        s_shaders.getShader(index_of<"DrawTowers">()).setUniform("u_dt", dt);
        s_shaders.getShader(index_of<"DrawTowers">()).use();
        glDispatchComputeIndirect(TOWERS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
        nvtx3::pop_range();
        POP_DEBUG_GL();

        nvtx3::push_range("Draw Units");
        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_units_array_ssbo.bind(UNITS_ARRAY_BUFFER_BINDING);
        s_units_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_draw_shape_instances_buffer.bind(NEW_AREA_EFFECTS_BUFFER_BINDING);
        s_beam_instances_buffer.bind(NEW_AGENTS_BUFFER_BINDING);
        particles::s_new_particle_spawners.bind(PARTICLE_SPAWNERS_IN_BUFFER_BINDING);
        s_shaders.getShader(index_of<"DrawUnits">()).setUniform("u_time", (float)g_time);
        s_shaders.getShader(index_of<"DrawUnits">()).setUniform("u_dt", dt);
        s_shaders.getShader(index_of<"DrawUnits">()).use();
        glDispatchComputeIndirect(UNITS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
        nvtx3::pop_range();
    }

    void draw(Renderer &window, LayersHolder &layers, Assets &assets, const glm::mat4 &view_mat)
    {
        glCheckError();
        PUSH_DEBUG_LITERAL_GL(0, "Draw Enemy System");

        using bf = BlendFactor;
        BlendParams bp = {
            bf::One,
            bf::OneMinusSrcAlpha,
            bf::One,
            bf::OneMinusSrcAlpha,
        };
        setBlendParams(bp);
        window.getTarget().bind();

        glBindVertexArray(s_particles_vao);
        s_indirect_draw_command_buffer.bind();

        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);

        if (g_show_targets)
        {
            ShaderProgram &draw_target_line_shader = s_shaders.getShader(index_of<"DrawTargetLine">());
            draw_target_line_shader.setUniform("u_view_projection", view_mat);
            draw_target_line_shader.use();
            glDrawArraysIndirect(GL_TRIANGLES, (void *)AGENTS_DRAW_DISPATCH_BUFFER_OFFSET);
        }

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ALIVE_IN_BUFFER_BINDING, 0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, AGENTS_ARRAY_BUFFER_BINDING, 0);
        glBindVertexArray(0);

        {
            TimingsBlock block{g_timings, "Draw Projectiles"};
            glCopyNamedBufferSubData(
                s_alive_projectiles_in_ssbo.getHandle(),
                s_indirect_draw_command_buffer.getHandle(),
                0,
                PROJECTILES_DRAW_DISPATCH_BUFFER_OFFSET + offsetof(DrawDispatchCommand, instance_count),
                4);
            glMemoryBarrier(GL_COMMAND_BARRIER_BIT);
            s_projectiles_array_ssbo.bind(PROJECTILES_ARRAY_BUFFER_BINDING);
            s_alive_projectiles_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
            s_shaders.getShader(index_of<"DrawProjectile">()).setUniform("u_view_projection", view_mat);
            s_shaders.getShader(index_of<"DrawProjectile">()).use();
            glBindVertexArray(s_particles_vao);
            glDrawArraysIndirect(GL_TRIANGLES, (void *)PROJECTILES_DRAW_DISPATCH_BUFFER_OFFSET);
        }

        {
            TimingsBlock block{g_timings, "Draw Beams"};
            layers.getCanvas("Bloom").getTarget().bind();

            glCopyNamedBufferSubData(
                s_towers_alive_in_ssbo.getHandle(),
                s_indirect_draw_command_buffer.getHandle(),
                0,
                TOWERS_DRAW_DISPATCH_BUFFER_OFFSET + offsetof(DrawDispatchCommand, instance_count),
                4);

            //! draw beams
            glCopyNamedBufferSubData(s_beam_instances_buffer.getHandle(),
                                     s_indirect_draw_command_buffer.getHandle(),
                                     0,
                                     HEALERS_DRAW_DISPATCH_BUFFER_OFFSET + offsetof(DrawDispatchCommand, instance_count),
                                     4);
            s_sprite_atlas_ubo.bind(TOWERS_TILE_ATLAS_UNIFORM_BINDING);
            assets.atlases.getTexture(TextureId::GameThings).bind();
            s_shaders.getShader(index_of<"DrawBeam">()).setUniform("u_view_projection", view_mat);
            s_shaders.getShader(index_of<"DrawBeam">()).use();
            s_beams_vertex_array.bind();
            glDrawArraysIndirect(GL_TRIANGLES, (void *)HEALERS_DRAW_DISPATCH_BUFFER_OFFSET);
            glCheckError();
            s_beam_instances_buffer.setData(4, &ZERO, 0);
        }

        window.getTarget().bind();
        // glCopyNamedBufferSubData(s_blob_instances_buffer.getHandle(),
        //                          s_indirect_draw_command_buffer.getHandle(),
        //                          0,
        //                          HEALERS_DRAW_DISPATCH_BUFFER_OFFSET + offsetof(DrawDispatchCommand, instance_count),
        //                          4);
        // glMemoryBarrier(GL_COMMAND_BARRIER_BIT);
        // s_sprite_atlas_ubo.bind(TOWERS_TILE_ATLAS_UNIFORM_BINDING);
        // assets.atlases.getTexture(TextureId::GameThings).bind();
        // s_shaders.getShader(index_of<"DrawBlob">()).setUniform("u_time", (float)g_time);
        // s_shaders.getShader(index_of<"DrawBlob">()).setUniform("u_view_projection", view_mat);
        // s_shaders.getShader(index_of<"DrawBlob">()).use();
        // s_blobs_vertex_array.bind();
        // glDrawArraysIndirect(GL_TRIANGLES, (void *)HEALERS_DRAW_DISPATCH_BUFFER_OFFSET);
        // s_blob_instances_buffer.setData(4, &ZERO, 0);

        // layers.getCanvas("Bloom").getTarget().bind();
        // glCopyNamedBufferSubData(s_tri_instances_buffer.getHandle(),
        //                          s_indirect_draw_command_buffer.getHandle(),
        //                          0,
        //                          HEALERS_DRAW_DISPATCH_BUFFER_OFFSET + offsetof(DrawDispatchCommand, instance_count),
        //                          4);
        // glMemoryBarrier(GL_COMMAND_BARRIER_BIT);
        // s_sprite_atlas_ubo.bind(TOWERS_TILE_ATLAS_UNIFORM_BINDING);
        // assets.atlases.getTexture(TextureId::GameThings).bind();
        // s_shaders.getShader(index_of<"DrawTriangle">()).setUniform("u_time", (float)g_time);
        // s_shaders.getShader(index_of<"DrawTriangle">()).setUniform("u_view_projection", view_mat);
        // s_shaders.getShader(index_of<"DrawTriangle">()).use();
        // s_tris_vertex_array.bind();
        // glDrawArraysIndirect(GL_TRIANGLES, (void *)HEALERS_DRAW_DISPATCH_BUFFER_OFFSET);
        // s_tri_instances_buffer.setData(4, &ZERO, 0);

        // glCopyNamedBufferSubData(s_gun_tower_instances_buffer.getHandle(),
        //                          s_indirect_draw_command_buffer.getHandle(),
        //                          0,
        //                          HEALERS_DRAW_DISPATCH_BUFFER_OFFSET + offsetof(DrawDispatchCommand, instance_count),
        //                          4);
        // glMemoryBarrier(GL_COMMAND_BARRIER_BIT);
        // s_sprite_atlas_ubo.bind(TOWERS_TILE_ATLAS_UNIFORM_BINDING);
        // assets.atlases.getTexture(TextureId::GameThings).bind();
        // s_shaders.getShader(index_of<"DrawGunTower">()).setUniform("u_time", (float)g_time);
        // s_shaders.getShader(index_of<"DrawGunTower">()).setUniform("u_view_projection", view_mat);
        // s_shaders.getShader(index_of<"DrawGunTower">()).use();
        // s_gun_towers_vertex_array.bind();
        // glDrawArraysIndirect(GL_TRIANGLES, (void *)HEALERS_DRAW_DISPATCH_BUFFER_OFFSET);
        // s_gun_tower_instances_buffer.setData(4, &ZERO, 0);

        // MAKE_INSTANCED_DRAW_CALL(rounded_rect, DrawRoundedRect);
        // MAKE_INSTANCED_DRAW_CALL(gun_tower, DrawGunTower);
        // MAKE_INSTANCED_DRAW_CALL(gun_tank, DrawGunTank);

        {
            TimingsBlock b{g_timings, "Sort Shapes"};
            countingSortGeneral(s_draw_shape_instances_buffer,
                                s_draw_shape_sorted_indices_buffer,
                                sizeof(ShapeVertexAttributes),
                                offsetof(ShapeVertexAttributes, depth));
        }
        {
            TimingsBlock b{g_timings, "Draw Shapes"};
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_BUFFER_UPDATE_BARRIER_BIT);
            s_draw_shape_instances_buffer.bind();
            s_indirect_dispatch_update_command_buffer.bind();
            glCopyNamedBufferSubData(s_draw_shape_instances_buffer.getHandle(),
                                     s_indirect_draw_command_buffer.getHandle(),
                                     0,
                                     HEALERS_DRAW_DISPATCH_BUFFER_OFFSET + offsetof(DrawDispatchCommand, instance_count),
                                     4);
            glMemoryBarrier(GL_COMMAND_BARRIER_BIT | GL_SHADER_STORAGE_BARRIER_BIT);
            s_sprite_atlas_ubo.bind(0);
            assets.atlases.getTexture(TextureId::GameThings).bind();
            s_shaders.getShader(index_of<"DrawShape">()).setUniform("u_view_projection", view_mat);
            s_shaders.getShader(index_of<"DrawShape">()).use();
            s_draw_shape_instances_buffer.bind(0);
            s_draw_shape_sorted_indices_buffer.bind(1);
            s_draw_shapes_vertex_array.bind();
            glDrawArraysIndirect(GL_TRIANGLES, (void *)HEALERS_DRAW_DISPATCH_BUFFER_OFFSET);
            s_draw_shape_instances_buffer.setData(4, &ZERO, 0);
        }

        window.getTarget().bind();
        // s_sprite_comps_array_ssbo.bind(SPRITE_COMPS_ARRAY_BUFFER_BINDING);
        // s_sprite_comps_alive_in_ssbo.bind(SPRITES_ALIVE_IN_BUFFER_BINDING);
        // s_sprite_atlas_ubo.bind(TOWERS_TILE_ATLAS_UNIFORM_BINDING);
        // assets.atlases.getTexture(TextureId::GameThings).bind();
        // s_shaders.getShader(index_of<"DrawSprite">()).setUniform("u_view_projection", view_mat);
        // s_shaders.getShader(index_of<"DrawSprite">()).use();
        // glDrawArraysIndirect(GL_TRIANGLES, (void *)SPRITES_DRAW_DISPATCH_BUFFER_OFFSET);

        glCopyNamedBufferSubData(
            s_area_effects_alive_in_ssbo.getHandle(),
            s_indirect_draw_command_buffer.getHandle(),
            0,
            AREA_EFFECTS_DRAW_DISPATCH_BUFFER_OFFSET + offsetof(DrawDispatchCommand, instance_count),
            4);
        s_area_effects_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_shaders.getShader(index_of<"DrawAreaEffect">()).setUniform("u_view_projection", view_mat);
        s_shaders.getShader(index_of<"DrawAreaEffect">()).use();
        glDrawArraysIndirect(GL_TRIANGLES, (void *)(AREA_EFFECTS_DRAW_DISPATCH_BUFFER_OFFSET));

        glCopyNamedBufferSubData(
            s_radial_area_effects_alive_in_ssbo.getHandle(),
            s_indirect_draw_command_buffer.getHandle(),
            0,
            AREA_EFFECTS_DRAW_DISPATCH_BUFFER_OFFSET + offsetof(DrawDispatchCommand, instance_count),
            4);
        s_radial_area_effects_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_shaders.getShader(index_of<"DrawRadialAreaEffect">()).setUniform("u_view_projection", view_mat);
        s_shaders.getShader(index_of<"DrawRadialAreaEffect">()).use();
        glDrawArraysIndirect(GL_TRIANGLES, (void *)(AREA_EFFECTS_DRAW_DISPATCH_BUFFER_OFFSET));

        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_towers_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_shaders.getShader(index_of<"DrawTowerHealthBar">()).setUniform("u_view_projection", view_mat);
        s_shaders.getShader(index_of<"DrawTowerHealthBar">()).use();
        glBindVertexArray(s_particles_vao);
        glDrawArraysIndirect(GL_TRIANGLES, (void *)TOWERS_DRAW_DISPATCH_BUFFER_OFFSET);

        glCopyNamedBufferSubData(
            s_units_alive_in_ssbo.getHandle(),
            s_indirect_draw_command_buffer.getHandle(),
            0,
            TOWERS_DRAW_DISPATCH_BUFFER_OFFSET + offsetof(DrawDispatchCommand, instance_count),
            4);
        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_units_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_unit_to_agents_ssbo.bind(SPRITE_COMPS_ARRAY_BUFFER_BINDING);
        s_shaders.getShader(index_of<"DrawUnitHealthBar">()).setUniform("u_view_projection", view_mat);
        s_shaders.getShader(index_of<"DrawUnitHealthBar">()).use();
        glBindVertexArray(s_particles_vao);
        glDrawArraysIndirect(GL_TRIANGLES, (void *)TOWERS_DRAW_DISPATCH_BUFFER_OFFSET);

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ALIVE_IN_BUFFER_BINDING, 0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, AGENTS_ARRAY_BUFFER_BINDING, 0);
        glBindBuffer(GL_DRAW_INDIRECT_BUFFER, 0);
        glBindVertexArray(0);

        POP_DEBUG_GL();

        if (g_draw_minimap)
        {
            TimingsBlock block{g_timings, "Minimap"};
            View minimap_view;
            minimap_view.setCenter(g_map.center());
            minimap_view.setSize(g_map.dim());
            //! draw minimap
            s_minimap_pixels->clear({0, 0, 0, 1});
            s_minimap_pixels->bind();
            glViewport(0, 0, s_minimap_pixels->getSize().x, s_minimap_pixels->getSize().y);
            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, render::s_map_ssbo);
            s_shaders.getShader(index_of<"DrawMapOnMinimap">()).setUniform("u_view_projection", getMatrix(minimap_view));
            s_shaders.getShader(index_of<"DrawMapOnMinimap">()).use();
            glBindVertexArray(s_particles_vao);
            // glDrawArraysInstanced(GL_TRIANGLES, 0, 6, g_map.tilesCount());

            glCopyNamedBufferSubData(
                s_alive_in_ssbo.getHandle(),
                s_indirect_draw_command_buffer.getHandle(),
                0,
                AGENTS_DRAW_DISPATCH_BUFFER_ID + offsetof(DrawDispatchCommand, instance_count),
                4);
            s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
            s_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
            glBindBuffer(GL_DRAW_INDIRECT_BUFFER, s_indirect_draw_command_buffer.getHandle());
            s_shaders.getShader(index_of<"DrawAgentsOnMinimap">()).setUniform("u_view_projection", getMatrix(minimap_view));
            s_shaders.getShader(index_of<"DrawAgentsOnMinimap">()).use();
            glBindVertexArray(s_particles_vao);
            glDrawArraysIndirect(GL_TRIANGLES, (void *)AGENTS_DRAW_DISPATCH_BUFFER_OFFSET);
            glCheckError();

            glm::mat4 world = glm::inverse(view_mat);
            glm::vec3 position = glm::vec3(world[3]);
            glm::vec3 scale(glm::length(glm::vec3(world[0])), glm::length(glm::vec3(world[1])), glm::length(glm::vec3(world[2])));
            s_shaders.getShader(index_of<"DrawViewOnMinimap">()).setUniform("u_view_projection", getMatrix(minimap_view));
            s_shaders.getShader(index_of<"DrawViewOnMinimap">()).setUniform("u_camera_center", Vec2{position.x, position.y});
            s_shaders.getShader(index_of<"DrawViewOnMinimap">()).setUniform("u_camera_scale", Vec2{scale.x, scale.y});
            s_shaders.getShader(index_of<"DrawViewOnMinimap">()).use();
            glBindVertexArray(s_particles_vao);
            glDrawArrays(GL_TRIANGLES, 0, 6);
        }
    }

    void drawLights(const glm::mat4 &view_mat)
    {
        PUSH_DEBUG_LITERAL_GL(0, "Draw Agents Light");
        render::getLightBuffer().bind();
        glViewport(0,
                   0,
                   render::getLightBuffer().getSize().x,
                   render::getLightBuffer().getSize().y);
        using bf = BlendFactor;
        setBlendParams(BlendParams{
            bf::SrcAlpha,
            bf::OneMinusSrcAlpha,
            bf::SrcAlpha,
            bf::OneMinusSrcAlpha,
        });

        glBindVertexArray(s_particles_vao);

        glCopyNamedBufferSubData(
            s_lights_alive_in_ssbo.getHandle(),
            s_indirect_draw_command_buffer.getHandle(),
            0,
            LIGHTS_DRAW_DISPATCH_BUFFER_OFFSET + offsetof(DrawDispatchCommand, instance_count),
            4);
        glCheckError();
        glMemoryBarrier(GL_COMMAND_BARRIER_BIT);
        glBindBuffer(GL_DRAW_INDIRECT_BUFFER, s_indirect_draw_command_buffer.getHandle());
        View light_buffer_view = render::getLightBufferView(g_map);
        s_lights_array_ssbo.bind(LIGHTS_ARRAY_BUFFER_BINDING);
        s_lights_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_shaders.getShader(index_of<"DrawLight">()).setUniform("u_view_projection", getMatrix(light_buffer_view));
        s_shaders.getShader(index_of<"DrawLight">()).use();
        glDrawArraysIndirect(GL_TRIANGLES, (void *)LIGHTS_DRAW_DISPATCH_BUFFER_OFFSET);
        glCheckError();

        glBindVertexArray(0);
        glBindBuffer(GL_DRAW_INDIRECT_BUFFER, 0);
        setBlendParams(BlendParams{
            bf::One,
            bf::OneMinusSrcAlpha,
            bf::One,
            bf::OneMinusSrcAlpha,
        });
        POP_DEBUG_GL();
    }

    void setAgentPos(uint32_t entity_id, Vec2 pos, Vec2 vel, Vec2 orient)
    {
        std::size_t pos_offset = offsetof(AgentsDataGPU, agents) + entity_id * sizeof(AgentGPU) + offsetof(AgentGPU, pos);
        std::size_t vel_offset = offsetof(AgentsDataGPU, agents) + entity_id * sizeof(AgentGPU) + offsetof(AgentGPU, vel);
        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_agents_array_ssbo.setData(sizeof(AgentGPU::pos),
                                    &pos,
                                    pos_offset);
        s_agents_array_ssbo.setData(sizeof(AgentGPU::vel),
                                    &vel,
                                    vel_offset);
        s_agents_array_ssbo.unbind();
    }
    void setAgentTarget(uint32_t entity_id, uint32_t target_id)
    {
        std::size_t target_offset = offsetof(AgentsDataGPU, agents) + entity_id * sizeof(AgentGPU) + offsetof(AgentGPU, target_id);
        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_agents_array_ssbo.setData(sizeof(AgentGPU::pos),
                                    &target_id,
                                    target_offset);
        s_agents_array_ssbo.unbind();
    }
    void insertProjectiles(const std::vector<ProjectileGPU> &projectiles)
    {
        std::copy(begin(projectiles),
                  end(projectiles),
                  begin(s_new_projectiles_gpu_data.new_projectiles) + s_new_projectiles_gpu_data.count);
        s_new_projectiles_gpu_data.count += projectiles.size();
    }
    void insertEnemy(AgentGPU agent)
    {
        s_new_agents_gpu_data.new_agents.at(s_new_agents_gpu_data.count) = agent;
        s_new_agents_gpu_data.count++;
    }

    AgentId insertTower(uint32_t cpu_id, TowerGPU tower, AgentGPU agent)
    {
        UnitCPU &cpu_unit = g_units.units[cpu_id];
        cpu_unit.pos = agent.pos;
        cpu_unit.vel = {0.f};
        cpu_unit.radius = getRadius(agent);
        cpu_unit.flags.set<UnitFlags::Building>();
        g_units.registerUnit(cpu_id);

        g_units.gpu[cpu_id].pos = agent.pos;
        g_units.gpu[cpu_id].vel = {0.f};
        g_units.gpu[cpu_id].focus_center = agent.pos;
        g_units.gpu[cpu_id].radius = getRadius(agent);
        g_units.gpu[cpu_id].status = 0;
        tower.cpu_id = cpu_id;

        s_new_towers_gpu_data.new_towers[s_new_towers_gpu_data.count] = {
            .entity = agent,
            .component = tower,
            .cpu_id = cpu_id,
        };
        s_new_towers_gpu_data.count++;

        return cpu_id;
    }
    void eraseUnits(std::vector<AgentId> cpu_ids)
    {
        uint32_t count = cpu_ids.size();
        s_units_alive_out_ssbo.bind(UNITS_ARRAY_BUFFER_BINDING);
        s_units_alive_out_ssbo.setData(4, &count, 0);
        s_units_alive_out_ssbo.setData(sizeof(uint32_t) * count, cpu_ids.data(), 4);

        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());
        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_unit_to_agents_ssbo.bind(SPRITE_COMPS_ARRAY_BUFFER_BINDING);
        s_shaders.getShader(index_of<"EraseUnits">()).use();
        glDispatchCompute(1, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
    }

    AgentId insertUnit(uint32_t cpu_id, AgentGPU agent, UnitGpu unit)
    {
        Vec2 pos = agent.pos;
        float radius = getRadius(agent);

        g_units.units[cpu_id].pos = pos;
        g_units.units[cpu_id].radius = radius;
        g_units.units[cpu_id].flags.set<UnitFlags::Simulated>();
        g_units.registerUnit(cpu_id);

        g_units.gpu[cpu_id].pos = pos;
        g_units.gpu[cpu_id].vel = {0.f};
        g_units.gpu[cpu_id].radius = radius;

        s_new_units_gpu_data.new_units[s_new_units_gpu_data.count] = {
            .agent = agent,
            .unit = unit,
            .cpu_id = cpu_id,
        };
        s_new_units_gpu_data.count++;

        return cpu_id;
    }

    AgentId insertPlayer(uint32_t cpu_id, AgentGPU agent, UnitGpu unit)
    {
        Vec2 pos = agent.pos;
        float radius = getRadius(agent);

        g_units.units[cpu_id].pos = pos;
        g_units.units[cpu_id].radius = radius;
        g_units.units[cpu_id].flags.set<UnitFlags::Player>();
        g_units.registerUnit(cpu_id);

        g_units.gpu[cpu_id].pos = pos;
        g_units.gpu[cpu_id].vel = {0.f};
        g_units.gpu[cpu_id].radius = radius;

        s_new_units_gpu_data.new_units[s_new_units_gpu_data.count] = {
            .agent = agent,
            .unit = unit,
            .cpu_id = cpu_id,
        };
        s_new_units_gpu_data.count++;

        return cpu_id;
    }

    void insertSpawner(std::vector<SpawnerGPU> spawners, AgentGPU agent, TowerGPU tower, uint32_t cpu_id)
    {
        //! add agent + tower
        tower.cpu_id = cpu_id;
        s_new_towers_gpu_data.new_towers[s_new_towers_gpu_data.count] = {
            .entity = agent,
            .component = tower,
            .cpu_id = cpu_id,
        };
        s_new_towers_gpu_data.count++;

        s_new_spawners_agent_gpu_data[s_new_spawners_agent_gpu_data_count].component_offset = s_new_spawners_components_gpu_data.count;
        s_new_spawners_agent_gpu_data[s_new_spawners_agent_gpu_data_count].cpu_id = cpu_id;
        s_new_spawners_agent_gpu_data[s_new_spawners_agent_gpu_data_count].component_count =
            static_cast<uint32_t>(spawners.size());
        s_new_spawners_agent_gpu_data_count++;

        //! add components
        for (auto &spawner : spawners)
        {
            s_new_spawners_components_gpu_data.new_spawners[s_new_spawners_components_gpu_data.count] = spawner;
            s_new_spawners_components_gpu_data.count++;
        }
    }
    void submitReadback(EventQueueResources &resources)
    {
        // Never overwrite a staging buffer with an outstanding readback.
        if (resources.readback_fence)
        {
            return;
        }

        glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);

        glCopyNamedBufferSubData(
            resources.queue_ssbo.getHandle(),
            resources.staging_buffer_ssbo,
            0,
            0,
            sizeof(EventQueueGPU));

        glMemoryBarrier(GL_CLIENT_MAPPED_BUFFER_BARRIER_BIT);

        resources.readback_fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    }
    bool tryConsumeReadback(EventQueueResources &resources)
    {
        if (!resources.readback_fence)
        {
            return false;
        }

        GLenum status = glClientWaitSync(resources.readback_fence, GL_SYNC_FLUSH_COMMANDS_BIT, 0);

        if (status == GL_TIMEOUT_EXPIRED)
        {
            return false;
        }

        if (status == GL_WAIT_FAILED)
        {
            // Handle synchronization error.
            return false;
        }

        glDeleteSync(resources.readback_fence);
        resources.readback_fence = nullptr;

        return true;
    }

    void submitStatsReadback()
    {
        if (s_unit_stats_readback_fence)
        {
            return;
        }

        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCopyNamedBufferSubData(s_unit_stats_ssbo.getHandle(),
                                 s_unit_stats_staging_buffer,
                                 0,
                                 0,
                                 AGENT_TYPES_COUNT * sizeof(AgentStats));
        glMemoryBarrier(GL_CLIENT_MAPPED_BUFFER_BARRIER_BIT);

        s_unit_stats_readback_fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    }

    bool tryConsumeStatsReadback()
    {
        if (!s_unit_stats_readback_fence)
        {
            return false;
        }

        GLenum status = glClientWaitSync(s_unit_stats_readback_fence, GL_SYNC_FLUSH_COMMANDS_BIT, 0);
        if (status == GL_TIMEOUT_EXPIRED)
        {
            return false;
        }
        if (status == GL_WAIT_FAILED)
        {
            glDeleteSync(s_unit_stats_readback_fence);
            s_unit_stats_readback_fence = nullptr;
            return false;
        }

        glDeleteSync(s_unit_stats_readback_fence);
        s_unit_stats_readback_fence = nullptr;

        glMemoryBarrier(GL_CLIENT_MAPPED_BUFFER_BARRIER_BIT);
        std::copy_n(s_unit_stats_mapped_data, AGENT_TYPES_COUNT, g_agent_stats.begin());
        return true;
    }

    void resetStats()
    {
        if (s_unit_stats_readback_fence)
        {
            glFinish();
            glDeleteSync(s_unit_stats_readback_fence);
            s_unit_stats_readback_fence = nullptr;
        }

        glClearNamedBufferData(s_unit_stats_ssbo.getHandle(), GL_R8UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, &ZERO);
        g_agent_stats.fill({});
        s_unit_stats_readback_frame = 0;
    }

    void parseEvents(GameWorld &world,
                     Vec2 view_center,
                     std::function<void(AgentId)> on_unit_erased,
                     std::function<void(EnemyType, Vec2, AgentId)> on_swarm_agent_death)
    {
        g_timings.begin("Readback");

        if (!s_unit_stats_readback_fence)
        {
            s_unit_stats_readback_frame++;
            if (s_unit_stats_readback_frame >= 30)
            {
                submitStatsReadback();
                s_unit_stats_readback_frame = 0;
            }
        }
        else
        {
            tryConsumeStatsReadback();
        }

        // --------------------------------
        // Submit readback
        // --------------------------------

        EventQueueResources &write_resources = s_event_queue_resources[s_gpu_write_queue_index];

        uint32_t next_write_index = (s_gpu_write_queue_index + 1) % EVENT_QUEUE_COUNT;
        EventQueueResources &next_write_resources = s_event_queue_resources[next_write_index];

        if (s_pending_queue_readbacks < EVENT_QUEUE_COUNT &&
            !write_resources.readback_fence &&
            !next_write_resources.readback_fence)
        {
            // Copy current GPU queue to its staging buffer.
            submitReadback(write_resources);

            s_pending_queue_readbacks++;

            // Switch to another queue.
            s_gpu_write_queue_index = next_write_index;

            // Reset the new GPU queue.
            next_write_resources.queue_ssbo.bind(EVENT_QUEUE_BUFFER_BINDING);
            next_write_resources.queue_ssbo.setData(sizeof(uint32_t), &ZERO, offsetof(EventQueueGPU, last));
        }

        g_timings.end("Readback");

        if (s_pending_queue_readbacks == 0)
        {
            return;
        }

        EventQueueResources &read_resources = s_event_queue_resources[s_read_queue_index];
        if (!read_resources.readback_fence)
        {
            return;
        }

        if (!tryConsumeReadback(read_resources))
        {
            return;
        }
        s_read_queue_index = (s_read_queue_index + 1) % EVENT_QUEUE_COUNT;
        s_pending_queue_readbacks--;

        // Process events
        EventQueueGPU &event_queue = *read_resources.mapped_data;
        uint32_t event_count = event_queue.last >= event_queue.first
                                   ? event_queue.last - event_queue.first
                                   : event_queue.events.size() - (event_queue.first - event_queue.last);
        for (uint32_t event_id = 0; event_id < event_count; ++event_id)
        {
            uint32_t i = (event_queue.first + event_id) % ((uint32_t)event_queue.events.size());
            EventGPU event = event_queue.events[i];
            if (event.type == SWARM_AGENT_DIED_EVENT_TYPE)
            {
                on_swarm_agent_death((EnemyType)event.data1, event.pos, event.killer_cpu_id);
            }
            if (event.type == UNIT_DIED_EVENT_TYPE)
            {
                onUnitErasedOnGpu(event.data1);
                on_unit_erased(event.data1);
            }
            else if (event.type == BUILDING_DESTROYED_EVENT_TYPE)
            {
                onUnitErasedOnGpu(event.data1);
                on_unit_erased(event.data1);
            }
            else if (event.type == GUN_PROJECTILE_SHOT_EVENT_TYPE)
            {
                // SoundSystem::play("EnergyShot2", utils::dist(event.pos, view_center));
            }
        }

        g_entity_count = event_queue.swarm_agents_alive_count;
        event_queue.first = event_queue.last;
    }

    void insertAreaEffect(AreaEffectGPU effect)
    {
        s_new_area_effects.area_effects[s_new_area_effects.count] = effect;
        s_new_area_effects.count++;
    }

    void insertRadialAreaEffect(RadialAreaEffect effect)
    {
        s_new_radial_area_effects.area_effects[s_new_radial_area_effects.count] = effect;
        s_new_radial_area_effects.count++;
    }

    void recompileShaders()
    {
        s_shaders.refresh();
    }
    void initRadixSort()
    {
        uint32_t collision_grid_cell_count = 1024 * 1024;
        s_prescan_in_ssbo.initialize(GlBufferType::SSBO, 4 + (((collision_grid_cell_count + 1023) / 1024) * 1024) * sizeof(uint32_t));
        s_prescan_out_ssbo.initialize(GlBufferType::SSBO, 4 + (((collision_grid_cell_count + 1023) / 1024) * 1024) * sizeof(uint32_t));
        s_counting_sort_ranks_ssbo.initialize(GlBufferType::SSBO, 4 + MAX_AGENTS_COUNT * sizeof(uint32_t));
        s_prescan_blocksum_in_ssbo.initialize(GlBufferType::SSBO, 4 + ((collision_grid_cell_count + 1023) / 1024) * sizeof(uint32_t));
        s_prescan_blocksum_out_ssbo.initialize(GlBufferType::SSBO, 4 + ((collision_grid_cell_count + 1023) / 1024) * sizeof(uint32_t));
        s_prescan_blocksum_garbage_ssbo.initialize(GlBufferType::SSBO, 4 + 4 * sizeof(uint32_t));

        s_keys_in_ssbo.initialize(GlBufferType::SSBO, MAX_AGENTS_COUNT * sizeof(uint32_t));
        s_keys_out_ssbo.initialize(GlBufferType::SSBO, MAX_AGENTS_COUNT * sizeof(uint32_t));
        s_vals_in_ssbo.initialize(GlBufferType::SSBO, MAX_AGENTS_COUNT * sizeof(uint32_t));
        s_vals_out_ssbo.initialize(GlBufferType::SSBO, MAX_AGENTS_COUNT * sizeof(uint32_t));
        s_inverted_vals_ssbo.initialize(GlBufferType::SSBO, 4 + MAX_AGENTS_COUNT * sizeof(uint32_t));

        //! we have at most 20 digit binary numbers so that's how big our histogram has to be?
        std::size_t histogram_size = 16 * ((MAX_AGENTS_COUNT + 256 - 1) / 256);
        s_hist_ssbo.initialize(GlBufferType::SSBO, 16 + histogram_size * sizeof(uint32_t));
        s_agents_simulation_in_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_AGENTS_COUNT * sizeof(SimulationAgentGPU));
        s_agents_simulation_out_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_AGENTS_COUNT * sizeof(SimulationAgentGPU));
        s_simulated_agents_alive_in_ssbo.initialize(GlBufferType::SSBO, 4 + MAX_AGENTS_COUNT * sizeof(uint32_t));
        s_simulated_agents_alive_out_ssbo.initialize(GlBufferType::SSBO, 4 + MAX_AGENTS_COUNT * sizeof(uint32_t));
        s_agents_collision_grid_ssbo.initialize(GlBufferType::SSBO, 2 * sizeof(uint32_t) * s_collision_grid_size.x * s_collision_grid_size.y);

        LABEL_AND_ZERO_BUFFER(s_keys_in_ssbo);
        LABEL_AND_ZERO_BUFFER(s_keys_out_ssbo);
        LABEL_AND_ZERO_BUFFER(s_vals_in_ssbo);
        LABEL_AND_ZERO_BUFFER(s_vals_out_ssbo);
        LABEL_AND_ZERO_BUFFER(s_agents_collision_grid_ssbo);
        LABEL_AND_ZERO_BUFFER(s_agents_simulation_in_ssbo);
        LABEL_AND_ZERO_BUFFER(s_agents_simulation_out_ssbo);
        LABEL_AND_ZERO_BUFFER(s_simulated_agents_alive_in_ssbo);
        LABEL_AND_ZERO_BUFFER(s_simulated_agents_alive_out_ssbo);
    }
    void radixSortIndices(uint32_t keyBits, GlBuffer &indices_in, GlBuffer &indices_out)
    {
        PUSH_DEBUG_LITERAL_GL(0, "Radix Sort Inds")
        static constexpr uint32_t TILE = 256;

        uint32_t passes = (keyBits + 3) / 4;

        glCopyNamedBufferSubData(indices_in.getHandle(), indices_out.getHandle(), 0, 0, 4);

        indices_in.bind(0);
        s_hist_ssbo.bind(1);
        s_indirect_dispatch_update_command_buffer.bind(GlBufferType::SSBO, AGENT_COMMAND_DISPATCH_BUFFER_BINDING);
        s_shaders.getShader(index_of<"WriteCommandRadix">()).use();
        glDispatchCompute(1, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_COMMAND_BARRIER_BIT);
        glCheckError();

        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());

        s_hist_ssbo.bind(4);
        for (uint32_t p = 0; p < passes; ++p)
        {
            uint32_t shift = p * 4;

            indices_in.bind(0);
            indices_out.bind(1);

            PUSH_DEBUG_LITERAL_GL(0, "Radix Sort Count")
            s_shaders.getShader(index_of<"RadixSortCountInds">()).setUniform("uShift", shift);
            s_shaders.getShader(index_of<"RadixSortCountInds">()).use();
            glDispatchComputeIndirect(RADIX_COMMAND_DISPATCH_BUFFER_OFFSET);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glCheckError();
            POP_DEBUG_GL();

            PUSH_DEBUG_LITERAL_GL(0, "Radix Sort Scan")
            s_shaders.getShader(index_of<"RadixSortScanInds">()).use();
            glDispatchCompute(1, 1, 1);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glCheckError();
            POP_DEBUG_GL();

            PUSH_DEBUG_LITERAL_GL(0, "Radix Sort Scatter")
            s_shaders.getShader(index_of<"RadixSortScatterInds">()).setUniform("uShift", shift);
            s_shaders.getShader(index_of<"RadixSortScatterInds">()).use();
            glDispatchComputeIndirect(RADIX_COMMAND_DISPATCH_BUFFER_OFFSET);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glCheckError();
            POP_DEBUG_GL();

            swapBuffers(indices_in, indices_out);
        }
        glCheckError();

        POP_DEBUG_GL();
    }

    //! preforms counting sort on grid_ids -> then simulates
    void simulateAgents(float dt)
    {
        {
            TimingsBlock block{g_timings, "Sort Agents"};

            glClearNamedBufferData(s_prescan_in_ssbo.getHandle(), GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, nullptr);
            glClearNamedBufferData(s_prescan_out_ssbo.getHandle(), GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, nullptr);
            glClearNamedBufferData(s_prescan_blocksum_in_ssbo.getHandle(), GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, nullptr);
            glClearNamedBufferData(s_prescan_blocksum_out_ssbo.getHandle(), GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, nullptr);

            //! copy the counts
            glCopyNamedBufferSubData(s_simulated_agents_alive_in_ssbo.getHandle(), s_vals_out_ssbo.getHandle(), 0, 0, 4);
            glCopyNamedBufferSubData(s_simulated_agents_alive_in_ssbo.getHandle(), s_keys_in_ssbo.getHandle(), 0, 0, 4);
            glCopyNamedBufferSubData(s_simulated_agents_alive_in_ssbo.getHandle(), s_agents_simulation_in_ssbo.getHandle(), 0, 0, 4);
            glCopyNamedBufferSubData(s_simulated_agents_alive_in_ssbo.getHandle(), s_agents_simulation_out_ssbo.getHandle(), 0, 0, 4);

            PUSH_DEBUG_LITERAL_GL(0, "Scatter Cell Ids")
            glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());
            s_agents_array_ssbo.bind(0);
            s_simulated_agents_alive_in_ssbo.bind(1);
            s_prescan_in_ssbo.bind(2);           //! will contain counts of grid_ids
            s_agents_simulation_in_ssbo.bind(3); //! will containt grid ids to be sorted
            s_counting_sort_ranks_ssbo.bind(4);
            s_agents_simulation_in_ssbo.bind(5);
            s_shaders.getShader(index_of<"ScatterCellIds">()).use();
            glDispatchComputeIndirect(SIMULATION_AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glCheckError();
            POP_DEBUG_GL();

            assert(s_collision_grid_size.x * s_collision_grid_size.y <= 1024 * 1024);

            PUSH_DEBUG_LITERAL_GL(0, "Counting Sort")
            s_simulated_agents_alive_in_ssbo.bind(0);
            s_agents_simulation_in_ssbo.bind(1);
            s_indirect_dispatch_update_command_buffer.bind(GlBufferType::SSBO, AGENT_COMMAND_DISPATCH_BUFFER_BINDING);
            s_shaders.getShader(index_of<"CountingSortWriteCommandGrid">()).use();
            glDispatchCompute(1, 1, 1);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_COMMAND_BARRIER_BIT);
            glCheckError();

            PUSH_DEBUG_LITERAL_GL(0, "Prescan 1")
            s_prescan_in_ssbo.bind(1);
            s_prescan_out_ssbo.bind(2);
            s_prescan_blocksum_in_ssbo.bind(3);
            s_shaders.getShader(index_of<"Prescan">()).use();
            glDispatchComputeIndirect(SORT_COMMAND_DISPATCH_BUFFER_OFFSET);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            POP_DEBUG_GL()

            PUSH_DEBUG_LITERAL_GL(0, "Prescan 2")
            s_prescan_blocksum_in_ssbo.bind(1);
            s_prescan_blocksum_out_ssbo.bind(2);
            s_prescan_blocksum_garbage_ssbo.bind(3);
            s_shaders.getShader(index_of<"Prescan">()).use();
            glDispatchComputeIndirect(SORT2_COMMAND_DISPATCH_BUFFER_OFFSET);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            POP_DEBUG_GL()

            PUSH_DEBUG_LITERAL_GL(0, "Sort")
            s_prescan_out_ssbo.bind(1);
            s_prescan_blocksum_out_ssbo.bind(2);
            s_counting_sort_ranks_ssbo.bind(3);
            s_agents_simulation_in_ssbo.bind(4);
            s_agents_simulation_out_ssbo.bind(5);
            s_shaders.getShader(index_of<"CountingSortSortGrid">()).use();
            glDispatchComputeIndirect(SIMULATION_AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            swapBuffers(s_agents_simulation_in_ssbo, s_agents_simulation_out_ssbo);
            POP_DEBUG_GL();
            POP_DEBUG_GL();
        }

        {
            TimingsBlock block{g_timings, "Simulate Agents"};

            PUSH_DEBUG_LITERAL_GL(0, "Fill CollisioN Grid")
            s_agents_simulation_in_ssbo.bind(0);
            s_agents_collision_grid_ssbo.bind(1);
            s_shaders.getShader(index_of<"FillAgentCollisionGrid">()).use();
            glDispatchComputeIndirect(SIMULATION_AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glCheckError();
            POP_DEBUG_GL();

            PUSH_DEBUG_LITERAL_GL(0, "Agent Simulation")
            s_agents_simulation_in_ssbo.bind(0);
            s_agents_simulation_out_ssbo.bind(1);
            s_agents_collision_grid_ssbo.bind(3);
            s_shaders.getShader(index_of<"SimulateAgentsForce">()).setUniform("u_dt", dt);
            s_shaders.getShader(index_of<"SimulateAgentsForce">()).setUniform("u_force_factor", s_simulation_properties.m_agent_repulsion_factor);
            s_shaders.getShader(index_of<"SimulateAgentsForce">()).use();
            glDispatchComputeIndirect(SIMULATION_AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            swapBuffers(s_agents_simulation_in_ssbo, s_agents_simulation_out_ssbo);

            s_shaders.getShader(index_of<"SimulateAgentsSolver">()).setUniform("u_dt", dt);
            for (uint32_t i = 0; i < s_simulation_properties.gpu_solver_iterations; ++i)
            {
                s_agents_simulation_in_ssbo.bind(0);
                s_agents_simulation_out_ssbo.bind(1);
                glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, render::s_map_ssbo);
                s_agents_collision_grid_ssbo.bind(3);
                s_shaders.getShader(index_of<"SimulateAgentsSolver">()).use();
                glDispatchComputeIndirect(SIMULATION_AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
                glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

                swapBuffers(s_agents_simulation_in_ssbo, s_agents_simulation_out_ssbo);
            }
            POP_DEBUG_GL();
            s_agents_simulation_in_ssbo.bind(0);
            s_agents_simulation_out_ssbo.bind(1);
            s_shaders.getShader(index_of<"SimulateAgentsIntegrate">()).setUniform("u_slow", s_simulation_properties.m_slow);
            s_shaders.getShader(index_of<"SimulateAgentsIntegrate">()).setUniform("u_dt", dt);
            s_shaders.getShader(index_of<"SimulateAgentsIntegrate">()).use();
            glDispatchComputeIndirect(SIMULATION_AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            swapBuffers(s_agents_simulation_in_ssbo, s_agents_simulation_out_ssbo);

            PUSH_DEBUG_LITERAL_GL(0, "Return Data")
            s_agents_simulation_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
            s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
            s_shaders.getShader(index_of<"ReturnSimulationData">()).use();
            glDispatchComputeIndirect(SIMULATION_AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glCheckError();
            POP_DEBUG_GL();

            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, 0);
            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, 0);
            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, 0);
            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 3, 0);
            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 4, 0);
            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ALIVE_IN_BUFFER_BINDING, 0);
            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ALIVE_OUT_BUFFER_BINDING, 0);
            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 20, 0);
            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 21, 0);
        }
    }

    //     void simulateAgents2(float dt)
    //     {
    //         glClearNamedBufferData(s_prescan_in_ssbo.getHandle(), GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, nullptr);
    //         glClearNamedBufferData(s_prescan_out_ssbo.getHandle(), GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, nullptr);
    //         glClearNamedBufferData(s_prescan_blocksum_in_ssbo.getHandle(), GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, nullptr);
    //         glClearNamedBufferData(s_prescan_blocksum_out_ssbo.getHandle(), GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, nullptr);

    //         PUSH_DEBUG_LITERAL_GL(0, "Scatter Cell Ids")
    //         glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());
    //         s_agents_array_ssbo.bind(0);
    //         s_simulated_agents_alive_in_ssbo.bind(1);
    //         s_prescan_in_ssbo.bind(2); //! will contain counts of grid_ids
    //         // s_keys_in_ssbo.bind(3); //! will containt grid ids to be sorted
    //         s_agents_simulation_in_ssbo.bind(3); //! will containt grid ids to be sorted
    //         s_counting_sort_ranks_ssbo.bind(4);
    //         s_agents_simulation_in_ssbo.bind(5);
    //         s_shaders.getShader(index_of<"ScatterCellIdsOld">()).use();
    //         glDispatchComputeIndirect(SIMULATION_AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
    //         glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
    //         glCheckError();
    //         POP_DEBUG_GL();

    //         assert(s_collision_grid_size.x * s_collision_grid_size.y <= 1024 * 1024);

    //         PUSH_DEBUG_LITERAL_GL(0, "Counting Sort")
    //         s_simulated_agents_alive_in_ssbo.bind(0);
    //         // s_keys_in_ssbo.bind(1);
    //         s_agents_simulation_in_ssbo.bind(1);
    //         s_indirect_dispatch_update_command_buffer.bind(GlBufferType::SSBO, AGENT_COMMAND_DISPATCH_BUFFER_BINDING);
    //         s_shaders.getShader(index_of<"CountingSortWriteCommandGrid">()).use();
    //         glDispatchCompute(1, 1, 1);
    //         glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_COMMAND_BARRIER_BIT);
    //         glCheckError();

    //         PUSH_DEBUG_LITERAL_GL(0, "Prescan 1")
    //         s_prescan_in_ssbo.bind(1);
    //         s_prescan_out_ssbo.bind(2);
    //         s_prescan_blocksum_in_ssbo.bind(3);
    //         s_shaders.getShader(index_of<"Prescan">()).use();
    //         glDispatchComputeIndirect(SORT_COMMAND_DISPATCH_BUFFER_OFFSET);
    //         glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
    //         POP_DEBUG_GL()

    //         PUSH_DEBUG_LITERAL_GL(0, "Prescan 2")
    //         s_prescan_blocksum_in_ssbo.bind(1);
    //         s_prescan_blocksum_out_ssbo.bind(2);
    //         s_prescan_blocksum_garbage_ssbo.bind(3);
    //         s_shaders.getShader(index_of<"Prescan">()).use();
    //         glDispatchComputeIndirect(SORT2_COMMAND_DISPATCH_BUFFER_OFFSET);
    //         glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
    //         POP_DEBUG_GL()

    //         PUSH_DEBUG_LITERAL_GL(0, "Sort")
    //         s_prescan_out_ssbo.bind(1);
    //         s_prescan_blocksum_out_ssbo.bind(2);
    //         s_counting_sort_ranks_ssbo.bind(3);
    //         s_keys_in_ssbo.bind(4);
    //         s_keys_out_ssbo.bind(5);
    //         s_simulated_agents_alive_in_ssbo.bind(6);
    //         s_vals_out_ssbo.bind(7);
    //         s_shaders.getShader(index_of<"CountingSortSortGridOld">()).use();
    //         glDispatchComputeIndirect(SIMULATION_AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
    //         glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
    //         POP_DEBUG_GL();
    //         POP_DEBUG_GL()

    //         swapBuffers(s_keys_in_ssbo, s_keys_out_ssbo);
    //         // swapBuffers(s_agents_simulation_in_ssbo, s_agents_simulation_out_ssbo);

    //         //! copy the count
    //         glCopyNamedBufferSubData(s_simulated_agents_alive_in_ssbo.getHandle(), s_vals_out_ssbo.getHandle(), 0, 0, 4);
    //         glCopyNamedBufferSubData(s_simulated_agents_alive_in_ssbo.getHandle(), s_keys_in_ssbo.getHandle(), 0, 0, 4);
    //         glCopyNamedBufferSubData(s_simulated_agents_alive_in_ssbo.getHandle(), s_agents_simulation_in_ssbo.getHandle(), 0, 0, 4);
    //         glCopyNamedBufferSubData(s_simulated_agents_alive_in_ssbo.getHandle(), s_agents_simulation_out_ssbo.getHandle(), 0, 0, 4);

    //         PUSH_DEBUG_LITERAL_GL(0, "Extract Sim")
    //         s_vals_out_ssbo.bind(20);
    //         s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
    //         s_agents_simulation_in_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
    //         s_shaders.getShader(index_of<"ExtractSimulationData2">()).use();
    //         glDispatchComputeIndirect(SIMULATION_AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
    //         glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
    //         glCheckError();
    //         POP_DEBUG_GL();

    //         PUSH_DEBUG_LITERAL_GL(0, "Fill CollisioN Grid")
    //         // s_keys_in_ssbo.bind(0);
    //         s_agents_simulation_in_ssbo.bind(0);
    //         s_agents_collision_grid_ssbo.bind(1);
    //         s_shaders.getShader(index_of<"FillAgentCollisionGrid2">()).use();
    //         glDispatchComputeIndirect(SIMULATION_AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
    //         glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
    //         glCheckError();
    //         POP_DEBUG_GL();

    // #define AGENTS_PHYSICS_ITERATIONS 4
    //         PUSH_DEBUG_LITERAL_GL(0, "Agent Simulation")
    //         s_shaders.getShader(index_of<"SimulateAgentsSolver2">()).setUniform("u_dt", dt);
    //         for (int i = 0; i < AGENTS_PHYSICS_ITERATIONS; ++i)
    //         {
    //             s_agents_simulation_in_ssbo.bind(0);
    //             s_agents_simulation_out_ssbo.bind(1);
    //             glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, render::s_map_ssbo);
    //             s_agents_collision_grid_ssbo.bind(3);
    //             s_shaders.getShader(index_of<"SimulateAgentsSolver2">()).use();
    //             glDispatchComputeIndirect(SIMULATION_AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
    //             glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

    //             swapBuffers(s_agents_simulation_in_ssbo, s_agents_simulation_out_ssbo);
    //         }
    //         s_agents_simulation_in_ssbo.bind(0);
    //         s_agents_simulation_out_ssbo.bind(1);
    //         s_shaders.getShader(index_of<"SimulateAgentsIntegrate2">()).setUniform("u_slow", s_simulation_properties.m_slow);
    //         s_shaders.getShader(index_of<"SimulateAgentsIntegrate2">()).setUniform("u_dt", dt);
    //         s_shaders.getShader(index_of<"SimulateAgentsIntegrate2">()).use();
    //         glDispatchComputeIndirect(SIMULATION_AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
    //         glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
    //         swapBuffers(s_agents_simulation_in_ssbo, s_agents_simulation_out_ssbo);

    //         POP_DEBUG_GL();

    //         PUSH_DEBUG_LITERAL_GL(0, "Return Data")
    //         s_agents_simulation_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
    //         s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
    //         s_shaders.getShader(index_of<"ReturnSimulationData2">()).use();
    //         glDispatchComputeIndirect(SIMULATION_AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
    //         glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
    //         glCheckError();
    //         POP_DEBUG_GL();

    //         glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, 0);
    //         glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, 0);
    //         glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, 0);
    //         glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 3, 0);
    //         glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 4, 0);
    //         glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ALIVE_IN_BUFFER_BINDING, 0);
    //         glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ALIVE_OUT_BUFFER_BINDING, 0);
    //         glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 20, 0);
    //         glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 21, 0);
    //     }

    void countingSort(GlBuffer &vals_in, GlBuffer &vals_out)
    {
        TimingsBlock block{g_timings, "Counting Sort"};
        PUSH_DEBUG_LITERAL_GL(0, "Prescan");

        constexpr uint32_t zero = 0;
        glClearNamedBufferData(s_prescan_in_ssbo.getHandle(), GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, nullptr);
        glClearNamedBufferData(s_prescan_out_ssbo.getHandle(), GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, nullptr);
        glClearNamedBufferData(s_prescan_blocksum_in_ssbo.getHandle(), GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, nullptr);
        glClearNamedBufferData(s_prescan_blocksum_out_ssbo.getHandle(), GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, nullptr);
        glCheckError();

        vals_in.bind(1);
        vals_out.bind(2);
        s_agents_array_ssbo.bind(3);
        s_indirect_dispatch_update_command_buffer.bind(GlBufferType::SSBO, AGENT_COMMAND_DISPATCH_BUFFER_BINDING);
        s_shaders.getShader(index_of<"CountingSortWriteCommand">()).use();
        glDispatchCompute(1, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_COMMAND_BARRIER_BIT);
        glCheckError();

        {
            TimingsBlock block{g_timings, "Count"};

            glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());

            PUSH_DEBUG_LITERAL_GL(0, "Counting Sort Count Count");
            vals_in.bind(1);
            s_prescan_in_ssbo.bind(2);
            s_counting_sort_ranks_ssbo.bind(3);
            s_shaders.getShader(index_of<"CountingSortCount">()).use();
            glDispatchComputeIndirect(SORT_COMMAND_DISPATCH_BUFFER_OFFSET);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glCheckError();
            POP_DEBUG_GL();
        }
        {
            TimingsBlock block{g_timings, "Scan"};

            PUSH_DEBUG_LITERAL_GL(0, "Prescan1");
            s_prescan_in_ssbo.bind(1);
            s_prescan_out_ssbo.bind(2);
            s_prescan_blocksum_out_ssbo.bind(3);
            s_shaders.getShader(index_of<"Prescan">()).use();
            glDispatchComputeIndirect(SORT_COMMAND_DISPATCH_BUFFER_OFFSET);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glCheckError();
            POP_DEBUG_GL();

            PUSH_DEBUG_LITERAL_GL(0, "Prescan2");
            s_prescan_blocksum_out_ssbo.bind(1);
            s_prescan_blocksum_in_ssbo.bind(2);
            s_prescan_blocksum_garbage_ssbo.bind(3);
            s_shaders.getShader(index_of<"Prescan">()).use();
            glDispatchComputeIndirect(SORT2_COMMAND_DISPATCH_BUFFER_OFFSET);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glCheckError();
            POP_DEBUG_GL();
        }
        {
            TimingsBlock block{g_timings, "Sort"};

            PUSH_DEBUG_LITERAL_GL(0, "Counting Sort Sort");
            s_prescan_out_ssbo.bind(1);
            vals_in.bind(2);
            vals_out.bind(3);
            s_prescan_blocksum_in_ssbo.bind(4);
            s_counting_sort_ranks_ssbo.bind(5);
            s_shaders.getShader(index_of<"CountingSortSort">()).use();
            glDispatchComputeIndirect(SORT_COMMAND_DISPATCH_BUFFER_OFFSET);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            glCheckError();
            POP_DEBUG_GL();
        }

        glCheckError();
        swapBuffers(vals_in, vals_out);

        POP_DEBUG_GL();
    }

    void countingSortGeneral(GlBuffer &vals_in,
                             GlBuffer &vals_out,
                             uint32_t sorted_struct_size,
                             uint32_t sorted_key_offset,
                             uint32_t max_key)
    {
        PUSH_DEBUG_LITERAL_GL(0, "Counting Sort General");

        constexpr uint32_t zero = 0;
        glClearNamedBufferData(s_prescan_in_ssbo.getHandle(), GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, nullptr);
        glClearNamedBufferData(s_prescan_out_ssbo.getHandle(), GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, nullptr);
        glClearNamedBufferData(s_prescan_blocksum_in_ssbo.getHandle(), GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, nullptr);
        glClearNamedBufferData(s_prescan_blocksum_out_ssbo.getHandle(), GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_BYTE, nullptr);
        glCheckError();

        glCopyNamedBufferSubData(vals_in.getHandle(), vals_out.getHandle(), 0, 0, 4);

        s_indirect_dispatch_update_command_buffer.bind(GlBufferType::SSBO, AGENT_COMMAND_DISPATCH_BUFFER_BINDING);
        s_shaders.getShader(index_of<"CountingSortWriteCommandGeneral">()).setUniform("u_max_key", max_key);
        s_shaders.getShader(index_of<"CountingSortWriteCommandGeneral">()).use();
        glDispatchCompute(1, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_COMMAND_BARRIER_BIT);
        glCheckError();

        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());

        PUSH_DEBUG_LITERAL_GL(0, "Counting Sort Count Count");
        vals_in.bind(1);
        s_prescan_in_ssbo.bind(2);
        s_counting_sort_ranks_ssbo.bind(3);
        s_shaders.getShader(index_of<"CountingSortCountGeneral">()).setUniform("u_sorted_struct_size", sorted_struct_size);
        s_shaders.getShader(index_of<"CountingSortCountGeneral">()).setUniform("u_sorted_key_offset", sorted_key_offset);
        s_shaders.getShader(index_of<"CountingSortCountGeneral">()).use();
        glDispatchComputeIndirect(SORT_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
        POP_DEBUG_GL();

        //! not implemented higher key values yet :(
        assert(max_key < 1024 * 1024);

        PUSH_DEBUG_LITERAL_GL(0, "Prescan1");
        s_prescan_in_ssbo.bind(1);
        s_prescan_out_ssbo.bind(2);
        s_prescan_blocksum_out_ssbo.bind(3);
        s_shaders.getShader(index_of<"Prescan">()).use();
        glDispatchComputeIndirect(SORT_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
        POP_DEBUG_GL();

        PUSH_DEBUG_LITERAL_GL(0, "Prescan2");
        s_prescan_blocksum_out_ssbo.bind(1);
        s_prescan_blocksum_in_ssbo.bind(2);
        s_prescan_blocksum_garbage_ssbo.bind(3);
        s_shaders.getShader(index_of<"Prescan">()).use();
        glDispatchComputeIndirect(SORT2_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
        POP_DEBUG_GL();

        PUSH_DEBUG_LITERAL_GL(0, "Counting Sort Sort");
        s_prescan_out_ssbo.bind(1);
        vals_in.bind(2);
        vals_out.bind(3);
        s_prescan_blocksum_in_ssbo.bind(4);
        s_counting_sort_ranks_ssbo.bind(5);
        s_shaders.getShader(index_of<"CountingSortSortGeneral">()).setUniform("u_sorted_struct_size", sorted_struct_size);
        s_shaders.getShader(index_of<"CountingSortSortGeneral">()).setUniform("u_sorted_key_offset", sorted_key_offset);
        s_shaders.getShader(index_of<"CountingSortSortGeneral">()).use();
        glDispatchComputeIndirect(SORT_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
        POP_DEBUG_GL();

        POP_DEBUG_GL();
    }

    void drawSelection(const std::vector<AgentId> &selection, Renderer &canvas, const glm::mat4 &view_mat)
    {
        canvas.getTarget().bind();

        uint32_t count = selection.size();
        s_selected_units_ssbo.setData(4, &count, 0);
        s_selected_units_ssbo.setData(count * sizeof(uint32_t), selection.data(), 4);

        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_units_array_ssbo.bind(UNITS_ARRAY_BUFFER_BINDING);
        s_selected_units_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_shaders.getShader(index_of<"DrawSelectedUnit">()).setUniform("u_view_projection", view_mat);
        s_shaders.getShader(index_of<"DrawSelectedUnit">()).use();
        glBindVertexArray(s_particles_vao);
        glDrawArraysInstanced(GL_TRIANGLES, 0, 6, count);
        glBindVertexArray(0);
    }

    void killAllEnemies()
    {
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());
        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_agents_deaths_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
        s_swarm_agents_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_shaders.getShader(index_of<"KillAllEnemies">()).use();
        glDispatchComputeIndirect(SWARM_AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glCheckError();
    }
    void killAllAgents()
    {
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());
        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_agents_deaths_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
        s_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_shaders.getShader(index_of<"KillAllEnemies">()).use();
        glDispatchComputeIndirect(SWARM_AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glCheckError();
    }

    void setView(const glm::mat4 &view_mat)
    {
        s_view_mat = view_mat;
    }

    GLuint getMinimapTextureId()
    {
        return s_minimap_pixels->getHandle();
    }

    void pushInstance(const ShapeVertexAttributes &instance_data)
    {
        s_draw_shape_instances.push(instance_data);
    }

    static constexpr uint32_t MAX_UI_ELEMENTS_COUNT = 100;
    static uint32_t s_towers_ui_count = 0;
    static GlBuffer s_towers_ui_ssbo;
    static GlBuffer s_agents_ui_ssbo;

    void initializeUITowers(const std::vector<TowerGPU> &ui_towers)
    {
        static bool s_towers_initialized = false;
        if (!s_towers_initialized)
        {
            s_towers_ui_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_UI_ELEMENTS_COUNT * sizeof(TowerGPU));
            s_agents_ui_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_UI_ELEMENTS_COUNT * sizeof(AgentGPU));
            s_towers_initialized = true;
        }
        s_towers_ui_count = ui_towers.size();
        s_towers_ui_ssbo.setData(4, (uint32_t *)&s_towers_ui_count, 0);
        s_towers_ui_ssbo.setData(s_towers_ui_count * sizeof(TowerGPU), ui_towers.data(), 16);
        glCheckError();
    }

    void drawUI(const glm::mat4 view_mat,
                const std::vector<AgentGPU> &agents,
                Assets &assets,
                float dt)
    {
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_BUFFER_UPDATE_BARRIER_BIT);
        s_agents_ui_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_agents_ui_ssbo.setData(agents.size() * sizeof(AgentGPU), agents.data(), 16);
        s_towers_ui_ssbo.bind(ALIVE_IN_BUFFER_BINDING);

        s_draw_shape_instances_buffer.bind(NEW_AREA_EFFECTS_BUFFER_BINDING);
        s_draw_shape_instances_buffer.setData(4, &ZERO, 0);
        //! animate towers
        PUSH_DEBUG_LITERAL_GL(0, "UI Towers");
        s_shaders.getShader(index_of<"AnimateTowersUI">()).setUniform("u_time", (float)g_time);
        s_shaders.getShader(index_of<"AnimateTowersUI">()).setUniform("u_dt", dt);
        s_shaders.getShader(index_of<"AnimateTowersUI">()).use();
        glDispatchCompute(s_towers_ui_count, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_BUFFER_UPDATE_BARRIER_BIT);
        glCheckError();

        //! draw submitted shapes
        countingSortGeneral(s_draw_shape_instances_buffer,
                            s_draw_shape_sorted_indices_buffer,
                            sizeof(ShapeVertexAttributes),
                            offsetof(ShapeVertexAttributes, depth));
        glCheckError();
        glCopyNamedBufferSubData(s_draw_shape_instances_buffer.getHandle(),
                                 s_indirect_draw_command_buffer.getHandle(),
                                 0,
                                 HEALERS_DRAW_DISPATCH_BUFFER_OFFSET + offsetof(DrawDispatchCommand, instance_count),
                                 sizeof(uint32_t));
        glMemoryBarrier(GL_COMMAND_BARRIER_BIT);
        glBindBuffer(GL_DRAW_INDIRECT_BUFFER, s_indirect_draw_command_buffer.getHandle());
        glCheckError();
        s_sprite_atlas_ubo.bind(0);
        assets.atlases.getTexture(TextureId::GameThings).bind();
        s_shaders.getShader(index_of<"DrawShape">()).setUniform("u_view_projection", view_mat);
        s_shaders.getShader(index_of<"DrawShape">()).use();
        s_draw_shape_instances_buffer.bind(0);
        s_draw_shape_sorted_indices_buffer.bind(1);
        glBindVertexArray(s_particles_vao);
        glDrawArraysIndirect(GL_TRIANGLES, (void *)HEALERS_DRAW_DISPATCH_BUFFER_OFFSET);
        s_draw_shape_instances_buffer.setData(4, &ZERO, 0);
        glCheckError();

        POP_DEBUG_GL();
    }

    void drawShapes(const glm::mat4 view_mat, bool gpu_sorted)
    {
        uint32_t instances_count = (uint32_t)s_draw_shape_instances.count();
        s_draw_shape_instances_buffer.setData(4, &instances_count, 0);
        s_draw_shape_instances_buffer.setData(s_draw_shape_instances.dataSize(), s_draw_shape_instances.data(), 16);
        if (gpu_sorted)
        {
            countingSortGeneral(s_draw_shape_instances_buffer,
                                s_draw_shape_sorted_indices_buffer,
                                sizeof(ShapeVertexAttributes),
                                offsetof(ShapeVertexAttributes, depth),
                                s_draw_shape_instances.count());
        }
        else
        {
            //! implement counting sort on cpu!!!
        }
        glMemoryBarrier(GL_COMMAND_BARRIER_BIT);

        // s_sprite_atlas_ubo.bind(0);
        // assets.atlases.getTexture(TextureId::GameThings).bind();
        s_shaders.getShader(index_of<"DrawShape">()).setUniform("u_view_projection", view_mat);
        s_shaders.getShader(index_of<"DrawShape">()).use();
        s_draw_shape_instances_buffer.bind(0);
        s_draw_shape_sorted_indices_buffer.bind(1);
        glDrawArraysInstanced(GL_TRIANGLES, 0, 6, s_draw_shape_instances.count());
        s_draw_shape_instances_buffer.setData(4, &ZERO, 0);
    }

    void insertShapeAnimation(ShapeAnimation shape_anim)
    {
        s_animated_shapes.push(shape_anim);
    }

    void drawAnimatedShapes(const glm::mat4 view_mat)
    {
        uint32_t instances_count = s_animated_shapes.count();
        s_animated_shape_instances_buffer.setData(4, &instances_count, 0);
        s_animated_shape_instances_buffer.setData(s_animated_shapes.dataSize(), s_animated_shapes.data(), 16);

        countingSortGeneral(s_animated_shape_instances_buffer,
                            s_draw_shape_sorted_indices_buffer,
                            sizeof(ShapeAnimation),
                            offsetof(ShapeAnimation, depth),
                            instances_count);

        // s_sprite_atlas_ubo.bind(0);
        // assets.atlases.getTexture(TextureId::GameThings).bind();
        s_shaders.getShader(index_of<"DrawShapeAnimation">()).setUniform("u_view_projection", view_mat);
        s_shaders.getShader(index_of<"DrawShapeAnimation">()).use();
        s_animated_shape_instances_buffer.bind(0);
        s_draw_shape_sorted_indices_buffer.bind(1);
        s_animated_shapes_vertex_array.bind();
        glDrawArraysInstanced(GL_TRIANGLES, 0, 6, instances_count);
        s_animated_shape_instances_buffer.setData(4, &ZERO, 0);

        s_animated_shapes.clear();
    }

    void setUpgrades(const Upgrades &upgrades)
    {
        s_upgrades_ubo.bind();
        s_upgrades_ubo.setData(sizeof(upgrades), &upgrades, 0);

        g_agent_bases.at(AgentType::GunTower).attack_speed = upgrades.gun_upgrades.base_attack_speed;
        g_agent_bases.at(AgentType::GunTower).damage = upgrades.gun_upgrades.base_damage;
        g_agent_bases.at(AgentType::GunTower).range = upgrades.gun_upgrades.base_range;
    }

} //! namespace agents