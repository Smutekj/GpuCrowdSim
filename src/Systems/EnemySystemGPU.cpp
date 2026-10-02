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

#ifdef DEBUG
#define PUSH_DEBUG_LITERAL_GL(id, msg) glPushDebugGroup(GL_DEBUG_SOURCE_APPLICATION, id, sizeof(msg), msg);
#define POP_DEBUG_GL() glPopDebugGroup();
#else
#define PUSH_DEBUG_LITERAL_GL(id, msg)
#define POP_DEBUG_GL()
#endif

#define STRINGIFY2(X) #X
#define STRINGIFYA(X) STRINGIFY2(X)

#define CREATE_STAGE(phase, stage_name)                                           \
    PUSH_DEBUG_LITERAL_GL(0, STRINGIFYA(phase) "-Update " STRINGIFYA(stage_name)) \
    nvtx3::push_range(STRINGIFYA(phase) "-Update " STRINGIFYA(stage_name));       \
    phase##update##stage_name(dt);                                                \
    nvtx3::pop_range();                                                           \
    POP_DEBUG_GL()

#define PREUPDATE_STAGE(stage_name) CREATE_STAGE(pre, stage_name)
#define UPDATE_STAGE(stage_name) CREATE_STAGE(, stage_name)
#define POSTUPDATE_STAGE(stage_name) CREATE_STAGE(post, stage_name)
#define SWAP_BUFFERS(buffer_name) swapBuffers(s_##buffer_name##_alive_in_ssbo, s_##buffer_name##_alive_out_ssbo)

#define LABEL_BUFFER(buffer_name) \
    glObjectLabel(GL_BUFFER, buffer_name.getHandle(), sizeof(STRINGIFY2(buffer_name)), STRINGIFY2(buffer_name));

//! Command Dispatch offsets
struct ComputeDispatchCommand
{
    uint32_t x = 0;
    uint32_t y = 1;
    uint32_t z = 1;
};
//! GENERATES OFFSET VALUES INTO DISPATCH COMMAND BUFFER
#define X(buffer_name) constexpr GLintptr buffer_name##_OFFSET = buffer_name##_ID * sizeof(ComputeDispatchCommand);
COMMAND_BUFFER_X_LIST(X)
#undef X

struct DrawDispatchCommand
{
    GLuint count = 6;
    GLuint instance_count = 0;
    GLuint first = 0;
    GLuint base_instance = 0;
};
constexpr GLintptr AGENTS_DRAW_DISPATCH_BUFFER_OFFSET = AGENTS_DRAW_DISPATCH_BUFFER_ID * sizeof(DrawDispatchCommand);
constexpr GLintptr PROJECTILES_DRAW_DISPATCH_BUFFER_OFFSET = PROJECTILES_DRAW_DISPATCH_BUFFER_ID * sizeof(DrawDispatchCommand);
constexpr GLintptr TOWERS_DRAW_DISPATCH_BUFFER_OFFSET = TOWERS_DRAW_DISPATCH_BUFFER_ID * sizeof(DrawDispatchCommand);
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
static inline constexpr int NULL_AGENT_ID_GPU = MAX_GPU_AGENTS_COUNT;
struct AgentsDataGPU
{
    uint32_t agent_freelist_head = NULL_AGENT_ID_GPU;
    uint32_t agents_count = 0;
    uint32_t max_agents_count = 0;
    uint32_t padding1;
    std::array<AgentGPU, MAX_GPU_AGENTS_COUNT> agents;
};

struct NewAreaEffectsGPU
{
    uint count = 0;
    uint padding1;
    uint padding2;
    uint padding3;

    std::array<AreaEffectGPU, 1000> area_effects;
};
static NewAreaEffectsGPU s_new_area_effects;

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
    };
    std::array<NewTowerData, MAX_TOWERS_COUNT> new_towers;
};
static NewTowersGPU s_new_towers_gpu_data;

struct NewSpawnersGPU
{
    alignas(8) uint32_t count;
    uint32_t padding1;
    uint32_t padding2;
    uint32_t padding3;
    struct Data
    {
        AgentGPU entity;
        SpawnerGPU component;
    };
    std::array<Data, MAX_TOWERS_COUNT> new_spawners;
};
static NewSpawnersGPU s_new_spawners_gpu_data;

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

static inline constexpr int MAX_AGENT_IN_CELL_COUNT = MAX_ENTRIES_PER_COLLISION_GRID_CELL;
struct AgentNeighbourCellData
{
    alignas(8) Vec2 pos;
    alignas(8) Vec2 vel;
    float radius;
    uint32_t entity_id;
};

struct GridDimensionsGPU
{
    alignas(8) Vec2i grid_size;
    alignas(8) Vec2 grid_lower_left;
    float grid_dim;
    int padding; // Renderdoc tells me it needs 32bytes for some reason????
};

struct MapGridDimensionsGPU
{
    alignas(8) Vec2 origin;
    alignas(8) Vec2i lower_left_chunk_coord;
    int chunks_in_map_count;
    int chunk_size;
    float tile_dim;
    int padding;
};

struct CollisionGridCell
{
    std::array<AgentNeighbourCellData, MAX_AGENT_IN_CELL_COUNT> collision_grid;
};

AgentGPU::AgentGPU()
    : pos({0.f}),
      vel({0.f}),
      orient({1.f, 0.f}),
      target_id(NULL_AGENT_ID),
      nav_pos({0.f}),
      max_speed(3.f * TILE_DIM),
      max_attack_speed(1),
      max_damage(10),
      status(0),
      motion_state(AGENT_STATE_CHASING),
      team_id(0),
      radius(TILE_DIM / 2.f),
      health(100.f),
      max_health(100.f),
      action_time(0.f),
      entity_id(0),
      generation(0),
      next_list_item(NULL_AGENT_ID),
      status_effects_list_head(NULL_EFFECT_ID)
{
}

AreaEffectGPU::AreaEffectGPU()
    : pos({0.f}),
      scale({TILE_DIM}),
      radius_angle({TILE_DIM, 0.f}),
      time(0.f),
      lifetime(10.f),
      status(0),
      type(0),
      team_id(0),
      entity_id(NULL_ENTITY_ID)
{
}

namespace agents
{
    constexpr uint32_t ZERO = 0;

    EnemySimulationProperties::EnemySimulationProperties()
        : m_slow(2.5f),
          m_max_particle_vel(3.f * TILE_DIM),
          m_max_particle_acc(10000.f),
          m_repulsion_force(7.0f)
    {
    }

    struct EventGPU
    {
        alignas(8) Vec2 pos;
        uint32_t type;
        uint32_t data1;
    };
    struct EventQueueGPU
    {
        uint32_t first;
        uint32_t last;
        uint32_t padding1;
        uint32_t padding2;
        std::array<EventGPU, MAX_EVENT_QUEUE_SIZE_GPU> events;
    };
    static GLsync s_readback_fence = nullptr;
    static uint32_t s_current_queue_index = 0;
    static uint32_t s_readback_fence_buffer_index;
    constexpr uint32_t EVENT_QUEUE_BUFFERS_COUNT = 4;
    struct EventQueueResources
    {
        GlBuffer queue_ssbo;
        GLuint staging_buffer_ssbo;
        EventQueueGPU *mapped_data;
        GLsync readback_fence;
    };
    std::array<EventQueueResources, EVENT_QUEUE_BUFFERS_COUNT> s_event_queue_resources;

    GlBuffer s_entity_array_ssbo;
    GlBuffer s_agents_array_ssbo;
    static GlBuffer s_projectiles_array_ssbo;
    static GlBuffer s_collision_grid_ssbo;
    static GlBuffer s_combat_grid_ssbo;
    GlBuffer s_alive_in_ssbo;
    static GlBuffer s_alive_out_ssbo;
    static GlBuffer s_new_agents_ssbo;
    static GlBuffer s_new_projectiles_ssbo;
    static GlBuffer s_alive_projectiles_in_ssbo;
    static GlBuffer s_alive_projectiles_out_ssbo;

    static GlBuffer s_status_effects_array_ssbo;
    static GlBuffer s_new_status_effects_ssbo;
    static GlBuffer s_filtered_new_status_effects_ssbo;
    static GlBuffer s_status_effects_alive_in_ssbo;
    static GlBuffer s_status_effects_alive_out_ssbo;

    static GlBuffer s_area_effects_array_ssbo;
    static GlBuffer s_new_area_effects_ssbo;
    static GlBuffer s_area_effects_alive_in_ssbo;
    static GlBuffer s_area_effects_alive_out_ssbo;

    static GlBuffer s_new_spawners_ssbo;
    static GlBuffer s_spawners_alive_in_ssbo;
    static GlBuffer s_spawners_alive_out_ssbo;

    static GlBuffer s_new_lights_ssbo;
    static GlBuffer s_lights_array_ssbo;
    static GlBuffer s_lights_alive_in_ssbo;
    static GlBuffer s_lights_alive_out_ssbo;

    static GlBuffer s_new_towers_ssbo;
    GlBuffer s_alive_towers_in_ssbo;
    static GlBuffer s_alive_towers_out_ssbo;
    static GlBuffer s_alive_repairers_in_ssbo;
    static GlBuffer s_alive_repairers_out_ssbo;

    static GlBuffer s_sprite_comps_array_ssbo;
    static GlBuffer s_sprite_comps_alive_in_ssbo;
    static GlBuffer s_sprite_comps_alive_out_ssbo;

    static GlBuffer s_combat_grid_dimensions_ubo;
    static GlBuffer s_collision_grid_dimensions_ubo;
    static GlBuffer s_map_grid_dimensions_ubo;
    static GlBuffer s_sprite_atlas_ubo;

    static GLuint s_particles_vao;
    static GLuint s_particles_vbo;

    static GlBuffer s_indirect_draw_command_buffer;
    GlBuffer s_indirect_dispatch_update_command_buffer;

    static Vec2 s_grid_center;

    constexpr int COMBAT_GRID_SIZE = 256;
    constexpr float COMBAT_GRID_DIM = TILE_DIM * 2.f;

    constexpr int COLLISION_GRID_SIZE = 512;
    constexpr float COLLISION_GRID_DIM = TILE_DIM / 2.f;
    using CollisionGridGPU = std::array<CollisionGridCell, COLLISION_GRID_SIZE * COLLISION_GRID_SIZE>;

    struct CombatGridCellGPU
    {
        uint32_t counts[MAX_TEAMS_COUNT];
        uint32_t heads[MAX_TEAMS_COUNT];
    };
    using CombatGridGPU = std::array<CombatGridCellGPU, COMBAT_GRID_SIZE * COMBAT_GRID_SIZE>;

    static ShaderProgramHolder s_shaders = ShaderProgramHolder(
        {
            std::filesystem::path{RESOURCES_DIR} / "Shaders/",
            std::filesystem::path{RESOURCES_DIR} / "Shaders/enemies/",
            std::filesystem::path{RESOURCES_DIR} / "Shaders/lygia/",
        });

    EnemySimulationProperties s_simulation_properties;
    inline bool s_show_targets = false;
    inline bool g_draw_collision_grid = false;
    inline std::size_t g_entity_count = 0;

    static void loadShaders();

    void init(Assets &assets)
    {
        loadShaders();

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
        glBufferData(GL_ARRAY_BUFFER,
                     sizeof(VERTEX_RECT),
                     VERTEX_RECT,
                     GL_STATIC_DRAW);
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
            glCheckError();

            GLbitfield flags = GL_MAP_READ_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT;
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
        s_entity_array_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_GPU_ENTITY_COUNT * sizeof(EntityGPU));
        s_collision_grid_ssbo.initialize(GlBufferType::SSBO, sizeof(CollisionGridGPU));
        s_combat_grid_ssbo.initialize(GlBufferType::SSBO, sizeof(CombatGridGPU));

        s_agents_array_ssbo.initialize(GlBufferType::SSBO, sizeof(AgentsDataGPU));
        s_new_agents_ssbo.initialize(GlBufferType::SSBO, sizeof(NewAgentsGPU));
        s_alive_in_ssbo.initialize(GlBufferType::SSBO, sizeof(uint32_t) + MAX_AGENTS_COUNT * sizeof(uint32_t));
        s_alive_out_ssbo.initialize(GlBufferType::SSBO, sizeof(uint32_t) + MAX_AGENTS_COUNT * sizeof(uint32_t));

        s_projectiles_array_ssbo.initialize(GlBufferType::SSBO, sizeof(ProjectilesDataGPU));
        s_new_projectiles_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_PROJECTILES_COUNT * sizeof(ProjectileGPU));
        s_alive_projectiles_in_ssbo.initialize(GlBufferType::SSBO, sizeof(uint32_t) + MAX_PROJECTILES_COUNT * sizeof(uint32_t));
        s_alive_projectiles_out_ssbo.initialize(GlBufferType::SSBO, sizeof(uint32_t) + MAX_PROJECTILES_COUNT * sizeof(uint32_t));

        s_status_effects_array_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_STATUS_EFFECTS_COUNT * sizeof(StatusEffectGPU));
        s_new_status_effects_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_STATUS_EFFECTS_COUNT * sizeof(StatusEffectGPU));
        s_filtered_new_status_effects_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_STATUS_EFFECTS_COUNT * sizeof(StatusEffectGPU));
        s_status_effects_alive_in_ssbo.initialize(GlBufferType::SSBO, sizeof(uint32_t) + MAX_STATUS_EFFECTS_COUNT * sizeof(uint32_t));
        s_status_effects_alive_out_ssbo.initialize(GlBufferType::SSBO, sizeof(uint32_t) + MAX_STATUS_EFFECTS_COUNT * sizeof(uint32_t));

        s_area_effects_array_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_AREA_EFFECTS_COUNT * sizeof(AreaEffectGPU));
        s_new_area_effects_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_AREA_EFFECTS_COUNT * sizeof(AreaEffectGPU));
        s_area_effects_alive_in_ssbo.initialize(GlBufferType::SSBO, sizeof(uint32_t) + MAX_AREA_EFFECTS_COUNT * sizeof(uint32_t));
        s_area_effects_alive_out_ssbo.initialize(GlBufferType::SSBO, sizeof(uint32_t) + MAX_AREA_EFFECTS_COUNT * sizeof(uint32_t));

        s_new_spawners_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_AREA_EFFECTS_COUNT * sizeof(NewSpawnersGPU::Data));
        s_spawners_alive_in_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_AREA_EFFECTS_COUNT * sizeof(SpawnerGPU));
        s_spawners_alive_out_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_AREA_EFFECTS_COUNT * sizeof(SpawnerGPU));

        s_new_lights_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_TOWERS_COUNT * sizeof(LightGPU));
        s_lights_array_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_TOWERS_COUNT * sizeof(LightGPU));
        s_lights_alive_in_ssbo.initialize(GlBufferType::SSBO, 4 + MAX_TOWERS_COUNT * sizeof(uint32_t));
        s_lights_alive_out_ssbo.initialize(GlBufferType::SSBO, 4 + MAX_TOWERS_COUNT * sizeof(uint32_t));

        s_new_towers_ssbo.initialize(GlBufferType::SSBO, sizeof(NewTowersGPU));
        s_alive_towers_in_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_TOWERS_COUNT * sizeof(TowerGPU));
        s_alive_towers_out_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_TOWERS_COUNT * sizeof(TowerGPU));

        s_sprite_comps_array_ssbo.initialize(GlBufferType::SSBO, 16 + MAX_SPRITE_COMPS_COUNT * sizeof(SpriteGPU));
        s_sprite_comps_alive_in_ssbo.initialize(GlBufferType::SSBO, sizeof(uint32_t) + MAX_SPRITE_COMPS_COUNT * sizeof(uint32_t));
        s_sprite_comps_alive_out_ssbo.initialize(GlBufferType::SSBO, sizeof(uint32_t) + MAX_SPRITE_COMPS_COUNT * sizeof(uint32_t));

        struct SpriteAtlas
        {
            alignas(16) Rectf tex_rects[TOWERS_TILE_ATLAS_SIZE];
        };
        SpriteAtlas s_sprite_atlas;
        s_sprite_atlas.tex_rects[0] = assets.atlases.getNormalizedRect(spriteId("LaserGun"));
        s_sprite_atlas.tex_rects[1] = assets.atlases.getNormalizedRect(spriteId("PlayerShip2"));
        s_sprite_atlas.tex_rects[2] = assets.atlases.getNormalizedRect(spriteId("PlayerShip1"));
        s_sprite_atlas.tex_rects[3] = assets.atlases.getNormalizedRect(spriteId("PlayerShip3"));

        s_combat_grid_dimensions_ubo.initialize(GlBufferType::UBO, sizeof(GridDimensionsGPU));
        s_collision_grid_dimensions_ubo.initialize(GlBufferType::UBO, sizeof(GridDimensionsGPU));
        s_map_grid_dimensions_ubo.initialize(GlBufferType::UBO, sizeof(MapGridDimensionsGPU));
        s_sprite_atlas_ubo.initialize(GlBufferType::UBO, sizeof(SpriteAtlas));
        s_sprite_atlas_ubo.setData(sizeof(SpriteAtlas), &s_sprite_atlas, 0);
        //! init arrays by settings freelist head to null and
        //! by using a specialized shader
        struct
        {
            uint32_t freelist_head = NULL_AGENT_ID_GPU;
            uint32_t agents_count = 0;
            uint32_t agetns_max_count = 0;
        } init_data;
        s_agents_array_ssbo.setData(sizeof(init_data), &init_data, 0);
        s_projectiles_array_ssbo.setData(sizeof(init_data), &init_data, 0);
        s_entity_array_ssbo.setData(sizeof(init_data), &init_data, 0);
        glCheckError();

        s_entity_array_ssbo.bind(ENTITY_ARRAY_BUFFER_BINDING);
        s_shaders.getShader(EnemiesShaderId::InitEntityArray).use();
        glDispatchCompute(MAX_GPU_ENTITY_COUNT, 1, 1);
        glCheckError();
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ENTITY_ARRAY_BUFFER_BINDING, 0);

        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_shaders.getShader(EnemiesShaderId::InitAgentsData).use();
        glDispatchCompute(MAX_GPU_AGENTS_COUNT, 1, 1);
        glCheckError();
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, AGENTS_ARRAY_BUFFER_BINDING, 0);

        s_projectiles_array_ssbo.bind(PROJECTILES_ARRAY_BUFFER_BINDING);
        s_shaders.getShader(EnemiesShaderId::InitProjectilesData).use();
        glDispatchCompute(MAX_PROJECTILES_COUNT, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, PROJECTILES_ARRAY_BUFFER_BINDING, 0);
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

        AgentGPU a;
        a.team_id = 0;
        a.health = 10000;
        a.max_health = 10000;
        a.max_speed = 1.f;
        addEnemies({0.f}, TILE_DIM / 3.f, a, 1);

        //! label buffers
        LABEL_BUFFER(s_entity_array_ssbo);
        LABEL_BUFFER(s_agents_array_ssbo);
        LABEL_BUFFER(s_projectiles_array_ssbo);
        LABEL_BUFFER(s_collision_grid_ssbo);
        LABEL_BUFFER(s_combat_grid_ssbo);
        LABEL_BUFFER(s_alive_in_ssbo);
        LABEL_BUFFER(s_alive_out_ssbo);
        LABEL_BUFFER(s_new_agents_ssbo);
        LABEL_BUFFER(s_new_projectiles_ssbo);
        LABEL_BUFFER(s_alive_projectiles_in_ssbo);
        LABEL_BUFFER(s_alive_projectiles_out_ssbo);
        LABEL_BUFFER(s_status_effects_array_ssbo);
        LABEL_BUFFER(s_new_status_effects_ssbo);
        LABEL_BUFFER(s_filtered_new_status_effects_ssbo);
        LABEL_BUFFER(s_status_effects_alive_in_ssbo);
        LABEL_BUFFER(s_status_effects_alive_out_ssbo);
        LABEL_BUFFER(s_area_effects_array_ssbo);
        LABEL_BUFFER(s_new_area_effects_ssbo);
        LABEL_BUFFER(s_area_effects_alive_in_ssbo);
        LABEL_BUFFER(s_area_effects_alive_out_ssbo);
        LABEL_BUFFER(s_new_towers_ssbo);
        LABEL_BUFFER(s_alive_towers_in_ssbo);
        LABEL_BUFFER(s_alive_towers_out_ssbo);
        LABEL_BUFFER(s_alive_repairers_in_ssbo);
        LABEL_BUFFER(s_alive_repairers_out_ssbo);
        LABEL_BUFFER(s_sprite_comps_array_ssbo);
        LABEL_BUFFER(s_sprite_comps_alive_in_ssbo);
        LABEL_BUFFER(s_sprite_comps_alive_out_ssbo);
        LABEL_BUFFER(s_spawners_alive_in_ssbo);
        LABEL_BUFFER(s_spawners_alive_out_ssbo);
        LABEL_BUFFER(s_new_spawners_ssbo);
        LABEL_BUFFER(s_lights_array_ssbo);
        LABEL_BUFFER(s_lights_alive_in_ssbo);
        LABEL_BUFFER(s_lights_alive_out_ssbo);
        LABEL_BUFFER(s_new_lights_ssbo);
        LABEL_BUFFER(s_sprite_comps_alive_in_ssbo);
        LABEL_BUFFER(s_sprite_comps_alive_out_ssbo);
        LABEL_BUFFER(s_combat_grid_dimensions_ubo);
        LABEL_BUFFER(s_collision_grid_dimensions_ubo);
        LABEL_BUFFER(s_map_grid_dimensions_ubo);
        LABEL_BUFFER(s_sprite_atlas_ubo);
        LABEL_BUFFER(s_indirect_draw_command_buffer);
        LABEL_BUFFER(s_indirect_dispatch_update_command_buffer);

        glCheckError();
    }

    void loadShaders()
    {
        std::filesystem::path absolute_path = {std::string{RESOURCES_DIR} + "Shaders/enemies/"};

        std::array<std::vector<ShaderRepresentation>, (int)EnemiesShaderId::Count> pipelines;
        //! #######################################
        //! ##############PROJECTILES##############
        //! #######################################
        pipelines[(int)EnemiesShaderId::InitProjectilesData] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"projectiles/initProjectilesData.comp"}},
        };
        pipelines[(int)EnemiesShaderId::SpawnProjectiles] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"projectiles/spawnProjectiles.comp"}},
        };
        pipelines[(int)EnemiesShaderId::UpdateProjectiles] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"projectiles/updateProjectile.comp"}},
        };
        pipelines[(int)EnemiesShaderId::WriteCommandProjectiles] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"projectiles/writeCommand.comp"}},
        };
        pipelines[(int)EnemiesShaderId::DrawProjectile] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"projectiles/drawProjectile.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"agent/drawEnemy.frag"}},
        };

        //! ##################################
        //! ##############TOWERS##############
        //! ##################################
        pipelines[(int)EnemiesShaderId::SpawnTowers] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"towers/spawnTower.comp"}},
        };
        pipelines[(int)EnemiesShaderId::WriteCommandTowers] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"towers/writeCommand.comp"}},
        };
        pipelines[(int)EnemiesShaderId::DistributeOnGridTowers] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"towers/distributeOnGrid.comp"}},
        };
        pipelines[(int)EnemiesShaderId::UpdateTowers] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"towers/updateTower.comp"}},
        };
        pipelines[(int)EnemiesShaderId::DrawTower] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"towers/drawTower.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"towers/drawTower.frag"}},
        };

        //! #####################################
        //! ##############SPAWNERSS##############
        //! #####################################
        pipelines[(int)EnemiesShaderId::SpawnSpawners] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"spawners/spawnSpawner.comp"}},
        };
        pipelines[(int)EnemiesShaderId::WriteCommandSpawners] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"spawners/writeCommand.comp"}},
        };
        pipelines[(int)EnemiesShaderId::DistributeOnGridSpawners] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"spawners/distributeOnGrid.comp"}},
        };
        pipelines[(int)EnemiesShaderId::UpdateSpawners] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"spawners/updateSpawner.comp"}},
        };

        //! ##################################
        //! ##############AGENTS##############
        //! ##################################
        pipelines[(int)EnemiesShaderId::InitEntityArray] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"initEntityArray.comp"}},
        };
        pipelines[(int)EnemiesShaderId::InitAgentsData] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/initAgentsData.comp"}},
        };
        pipelines[(int)EnemiesShaderId::DistributeOnGrid] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/distributeOnGrid.comp"}},
        };
        pipelines[(int)EnemiesShaderId::SpawnAgents] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/spawnEntities.comp"}},
        };
        pipelines[(int)EnemiesShaderId::KillAgents] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/killEntities.comp"}},
        };
        pipelines[(int)EnemiesShaderId::ZeroGrid] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"zeroNeighbourGrid.comp"}},
        };
        pipelines[(int)EnemiesShaderId::ZeroCombatGrid] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"zeroCombatGrid.comp"}},
        };
        pipelines[(int)EnemiesShaderId::UpdateAgents] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/updateAgents.comp"}},
        };
        pipelines[(int)EnemiesShaderId::NavigateAgents] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/navigateAgents.comp"}},
        };
        // pipelines[(int)EnemiesShaderId::CollideAgents] = {
        //     {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/collideAgents.comp"}},
        // };
        pipelines[(int)EnemiesShaderId::ConstraintAgentsMap] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/constraintAgentsMap.comp"}},
        };
        pipelines[(int)EnemiesShaderId::VerletPosIntegration] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/verletIntegratePosStep.comp"}},
        };
        pipelines[(int)EnemiesShaderId::FindTarget] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/findTarget.comp"}},
        };
        pipelines[(int)EnemiesShaderId::WriteCommand] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"agent/writeCommandBuffers.comp"}},
        };
        pipelines[(int)EnemiesShaderId::DrawEnemy] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"agent/drawEnemy.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"../entities/blob.frag"}},
        };
        pipelines[(int)EnemiesShaderId::DrawTargetLine] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"agent/drawTargetLine.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"agent/drawTargetLine.frag"}},
        };
        //! ##################################
        //! ##############SPRITES#############
        //! ##################################
        pipelines[(int)EnemiesShaderId::UpdateSprite] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"render/updateSprite.comp"}},
        };
        pipelines[(int)EnemiesShaderId::DrawSprite] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"render/drawSprite.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"render/drawSprite.frag"}},
        };
        pipelines[(int)EnemiesShaderId::WriteCommandSprites] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"render/writeCommand.comp"}},
        };
        //! ##################################
        //! ##############LIGHTS##############
        //! ##################################
        pipelines[(int)EnemiesShaderId::SpawnLights] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"lights/spawnLight.comp"}},
        };
        pipelines[(int)EnemiesShaderId::UpdateLights] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"lights/updateLight.comp"}},
        };
        pipelines[(int)EnemiesShaderId::DrawLight] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"lights/drawLight.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"lights/drawLight.frag"}},
        };
        pipelines[(int)EnemiesShaderId::WriteCommandLights] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"lights/writeCommand.comp"}},
        };
        //! ###################################
        //! ##############STATUSES#############
        //! ###################################
        pipelines[(int)EnemiesShaderId::SpawnStatusEffects] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"status/spawnStatusEffect.comp"}},
        };
        pipelines[(int)EnemiesShaderId::FilterNewStatusEffects] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"status/filterNewStatusEffects.comp"}},
        };
        pipelines[(int)EnemiesShaderId::WriteCommandStatusEffects] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"status/writeCommand.comp"}},
        };
        pipelines[(int)EnemiesShaderId::ResetStatusEffectList] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"status/resetStatusEffectList.comp"}},
        };
        pipelines[(int)EnemiesShaderId::UpdateStatusEffect] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"status/updateStatusEffect.comp"}},
        };
        pipelines[(int)EnemiesShaderId::SpawnAreaEffect] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"effects/spawnAreaEffect.comp"}},
        };
        pipelines[(int)EnemiesShaderId::WriteCommandAreaEffects] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"effects/writeCommand.comp"}},
        };
        pipelines[(int)EnemiesShaderId::UpdateAreaEffect] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"effects/updateAreaEffect.comp"}},
        };
        pipelines[(int)EnemiesShaderId::DrawAreaEffect] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"effects/drawAreaEffect.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"effects/drawAreaEffect.frag"}},
        };

        // pipelines[(int)EnemiesShaderId::DrawCollisionGrid] = {
        //     {ShaderType::Vertex, absolute_path / std::filesystem::path{"drawCollisionGridCell.vert"}},
        //     {ShaderType::Fragment, absolute_path / std::filesystem::path{"drawGridCell.frag"}},
        // };

        int i = 0;
        for (auto &pipeline : pipelines)
        {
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
            s_shaders.insertShader(enumToString((EnemiesShaderId)(i)), pipeline);
            i++;
        }
    }
    static void preupdateLights(float dt);
    static void updateLights(float dt);
    static void postupdateLights(float dt);

    static void preupdateSpawners(float dt);
    static void updateSpawners(float dt);
    static void postupdateSpawners(float dt);

    static void preupdateTowers(float dt);
    static void updateTowers(float dt);
    static void postupdateTowers(float dt);

    static void preupdateStatusEffects(float dt);
    static void updateStatusEffects(float dt);
    static void postupdateStatusEffects(float dt);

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

    void update(float dt, Vec2 grid_center, Vec2 mouse_pos)
    {
        NVTX3_FUNC_RANGE();

        s_grid_center = grid_center;
        utils::Vector2i grid_size = {COLLISION_GRID_SIZE, COLLISION_GRID_SIZE};

        //! bind grid and map dimensions UBOs
        GridDimensionsGPU combat_grid_dimensions = {
            .grid_size = {COMBAT_GRID_SIZE},
            .grid_lower_left = grid_center - Vec2{COMBAT_GRID_SIZE} / 2.f * COMBAT_GRID_DIM,
            .grid_dim = COMBAT_GRID_DIM};
        s_combat_grid_dimensions_ubo.bind(COMBAT_GRID_DIMENSIONS_UNIFORM_BINDING);
        s_combat_grid_dimensions_ubo.setData(sizeof(combat_grid_dimensions), &combat_grid_dimensions, 0);

        GridDimensionsGPU collision_grid_dimensions = {
            .grid_size = {COLLISION_GRID_SIZE},
            .grid_lower_left = grid_center - Vec2{COLLISION_GRID_SIZE} / 2.f * COLLISION_GRID_DIM,
            .grid_dim = COLLISION_GRID_DIM};
        s_collision_grid_dimensions_ubo.bind(COLLISION_GRID_DIMENSIONS_UNIFORM_BINDING);
        s_collision_grid_dimensions_ubo.setData(sizeof(collision_grid_dimensions), &collision_grid_dimensions, 0);

        MapGridDimensionsGPU map_grid_dimensions{
            .origin = WORLD_CENTER,
            .lower_left_chunk_coord = g_map.lower_left_coord,
            .chunks_in_map_count = CHUNKS_IN_MAP_COUNT,
            .chunk_size = (int)CHUNK_SIZE,
            .tile_dim = (float)TILE_DIM};
        s_map_grid_dimensions_ubo.bind(MAP_GRID_DIMENSIONS_UNIFORM_BINDING);
        s_map_grid_dimensions_ubo.setData(sizeof(map_grid_dimensions), &map_grid_dimensions, 0);
        glCheckError();

        s_entity_array_ssbo.bind(ENTITY_ARRAY_BUFFER_BINDING);
        EventQueueResources &queue_resources = s_event_queue_resources[s_current_queue_index];
        queue_resources.queue_ssbo.bind(EVENT_QUEUE_BUFFER_BINDING);
        queue_resources.queue_ssbo.setData(4, &ZERO, offsetof(EventQueueGPU, last));
        glCheckError();

        //! bind map ssbo
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, render::s_map_ssbo);

        PREUPDATE_STAGE(StatusEffects);
        PREUPDATE_STAGE(AreaEffects);
        PREUPDATE_STAGE(Agents);
        PREUPDATE_STAGE(Towers);
        PREUPDATE_STAGE(Spawners);
        PREUPDATE_STAGE(Lights);
        PREUPDATE_STAGE(Projectiles);
        PREUPDATE_STAGE(Sprites);

        UPDATE_STAGE(StatusEffects);
        UPDATE_STAGE(AreaEffects);
        UPDATE_STAGE(Agents);
        UPDATE_STAGE(Towers);
        UPDATE_STAGE(Spawners);
        UPDATE_STAGE(Lights);
        UPDATE_STAGE(Projectiles);
        UPDATE_STAGE(Sprites);

        POSTUPDATE_STAGE(StatusEffects);
        POSTUPDATE_STAGE(AreaEffects);
        POSTUPDATE_STAGE(Agents);
        POSTUPDATE_STAGE(Towers);
        POSTUPDATE_STAGE(Spawners);
        POSTUPDATE_STAGE(Lights);
        POSTUPDATE_STAGE(Projectiles);
        POSTUPDATE_STAGE(Sprites);

        swapBuffers(s_area_effects_alive_in_ssbo, s_area_effects_alive_out_ssbo);
        swapBuffers(s_status_effects_alive_in_ssbo, s_status_effects_alive_out_ssbo);
        swapBuffers(s_alive_in_ssbo, s_alive_out_ssbo);
        swapBuffers(s_alive_towers_in_ssbo, s_alive_towers_out_ssbo);
        swapBuffers(s_alive_projectiles_in_ssbo, s_alive_projectiles_out_ssbo);
        swapBuffers(s_spawners_alive_in_ssbo, s_spawners_alive_out_ssbo);
        swapBuffers(s_sprite_comps_alive_in_ssbo, s_sprite_comps_alive_out_ssbo);
        swapBuffers(s_lights_alive_in_ssbo, s_lights_alive_out_ssbo);

        //! copy data that will be sent to CPU into staging buffers
        glCopyNamedBufferSubData(queue_resources.queue_ssbo.getHandle(),
                                 queue_resources.staging_buffer_ssbo,
                                 0,
                                 0,
                                 sizeof(EventQueueGPU));
        glCheckError();
        queue_resources.readback_fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
        s_current_queue_index = (s_current_queue_index + 1) % s_event_queue_resources.size();
        queue_resources.queue_ssbo.unbind();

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
    }

    void preupdateStatusEffects(float dt)
    {
        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_status_effects_array_ssbo.bind(STATUS_EFFECTS_ARRAY_BUFFER_BINDING);
        s_status_effects_alive_in_ssbo.bind(STATUS_EFFECTS_ALIVE_IN_BUFFER_BINDING);
        s_status_effects_alive_out_ssbo.bind(STATUS_EFFECTS_ALIVE_OUT_BUFFER_BINDING);

        // nvtx3::push_range("Update Status Effects");
        // s_shaders.getShader(EnemiesShaderId::WriteCommandStatusEffects).use();
        // glDispatchCompute(1, 1, 1);
        // glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_COMMAND_BARRIER_BIT);
        // glCheckError();
        glCopyNamedBufferSubData(
            s_status_effects_alive_in_ssbo.getHandle(),
            s_indirect_dispatch_update_command_buffer.getHandle(),
            0,
            STATUS_EFFECTS_COMMAND_DISPATCH_BUFFER_OFFSET + offsetof(ComputeDispatchCommand, x),
            4);
        s_status_effects_alive_out_ssbo.setData(4, &ZERO, 0);

        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());
        glCheckError();
        s_shaders.getShader(EnemiesShaderId::ResetStatusEffectList).use();
        glDispatchComputeIndirect(STATUS_EFFECTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();

        //! bind the command dispatch buffer containing alive counts
        glCheckError();
        s_shaders.getShader(EnemiesShaderId::UpdateStatusEffect).setUniform("u_dt", dt);
        s_shaders.getShader(EnemiesShaderId::UpdateStatusEffect).use();
        glDispatchComputeIndirect(STATUS_EFFECTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();

        glCopyNamedBufferSubData(
            s_new_status_effects_ssbo.getHandle(),
            s_indirect_dispatch_update_command_buffer.getHandle(),
            0,
            NEW_STATUS_EFFECTS_COMMAND_DISPATCH_BUFFER_OFFSET + offsetof(ComputeDispatchCommand, x),
            4);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_COMMAND_BARRIER_BIT);
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());

        s_new_status_effects_ssbo.bind(STATUS_EFFECTS_ALIVE_IN_BUFFER_BINDING);
        s_filtered_new_status_effects_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_shaders.getShader(EnemiesShaderId::FilterNewStatusEffects).use();
        glDispatchComputeIndirect(NEW_STATUS_EFFECTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glCopyNamedBufferSubData(
            s_filtered_new_status_effects_ssbo.getHandle(),
            s_indirect_dispatch_update_command_buffer.getHandle(),
            0,
            NEW_STATUS_EFFECTS_COMMAND_DISPATCH_BUFFER_OFFSET + offsetof(ComputeDispatchCommand, x),
            4);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_COMMAND_BARRIER_BIT);

        s_filtered_new_status_effects_ssbo.bind(STATUS_EFFECTS_ALIVE_IN_BUFFER_BINDING);
        s_status_effects_alive_out_ssbo.bind(STATUS_EFFECTS_ALIVE_OUT_BUFFER_BINDING);
        particles::s_new_particle_spawners.bind(PARTICLE_SPAWNERS_IN_BUFFER_BINDING);
        s_shaders.getShader(EnemiesShaderId::SpawnStatusEffects).use();
        glDispatchComputeIndirect(NEW_STATUS_EFFECTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
        s_new_status_effects_ssbo.bind(STATUS_EFFECTS_ALIVE_IN_BUFFER_BINDING);
        s_new_status_effects_ssbo.setData(4, &ZERO, 0);
        s_filtered_new_status_effects_ssbo.bind(STATUS_EFFECTS_ALIVE_IN_BUFFER_BINDING);
        s_filtered_new_status_effects_ssbo.setData(4, &ZERO, 0);
        nvtx3::pop_range();
    }

    void preupdateAreaEffects(float dt)
    {
        s_area_effects_array_ssbo.bind(AREA_EFFECTS_ARRAY_BUFFER_BINDING);
        s_area_effects_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_area_effects_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);

        s_indirect_dispatch_update_command_buffer.bind(GlBufferType::SSBO, AGENT_COMMAND_DISPATCH_BUFFER_BINDING);
        s_shaders.getShader(EnemiesShaderId::WriteCommandAreaEffects).use();
        glDispatchCompute(1, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_COMMAND_BARRIER_BIT);
        glCheckError();

        uint32_t new_count = s_new_area_effects.count;
        s_new_area_effects_ssbo.setData(16 + new_count * sizeof(AreaEffectGPU), &s_new_area_effects, 0);
        s_new_area_effects.count = 0;
    }
    void updateAreaEffects(float dt)
    {
        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_area_effects_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_area_effects_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_area_effects_array_ssbo.bind(AREA_EFFECTS_ARRAY_BUFFER_BINDING);
        s_new_status_effects_ssbo.bind(STATUS_EFFECTS_ALIVE_IN_BUFFER_BINDING);
        s_combat_grid_ssbo.bind(COMBAT_GRID_BUFFER_BINDING);

        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());
        s_shaders.getShader(EnemiesShaderId::UpdateAreaEffect).setUniform("u_dt", dt);
        s_shaders.getShader(EnemiesShaderId::UpdateAreaEffect).use();
        glDispatchComputeIndirect(AREA_EFFECTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
    }

    void postupdateAreaEffects(float dt)
    {
        s_area_effects_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_area_effects_array_ssbo.bind(AREA_EFFECTS_ARRAY_BUFFER_BINDING);
        s_new_area_effects_ssbo.bind(NEW_AREA_EFFECTS_BUFFER_BINDING);

        glCopyNamedBufferSubData(
            s_new_area_effects_ssbo.getHandle(),
            s_indirect_dispatch_update_command_buffer.getHandle(),
            0,
            NEW_AREA_EFFECTS_COMMAND_DISPATCH_BUFFER_OFFSET + offsetof(ComputeDispatchCommand, x),
            4);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_COMMAND_BARRIER_BIT);

        s_shaders.getShader(EnemiesShaderId::SpawnAreaEffect).use();
        glDispatchComputeIndirect(NEW_AREA_EFFECTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

        s_area_effects_alive_in_ssbo.unbind();
        s_area_effects_alive_out_ssbo.unbind();
    }

    void updateStatusEffects(float dt)
    {
    }

    void postupdateStatusEffects(float dt)
    {
    }

    void preupdateSprites(float dt)
    {
        s_sprite_comps_alive_out_ssbo.bind(SPRITES_ALIVE_IN_BUFFER_BINDING);
        s_sprite_comps_alive_out_ssbo.setData(4, &ZERO, 0);
    }

    void updateSprites(float dt)
    {
        s_sprite_comps_array_ssbo.bind(SPRITE_COMPS_ARRAY_BUFFER_BINDING);
        s_sprite_comps_alive_in_ssbo.bind(SPRITES_ALIVE_IN_BUFFER_BINDING);
        s_sprite_comps_alive_out_ssbo.bind(SPRITES_ALIVE_OUT_BUFFER_BINDING);

        s_indirect_dispatch_update_command_buffer.bind(GlBufferType::SSBO, AGENT_COMMAND_DISPATCH_BUFFER_BINDING);
        glCheckError();
        nvtx3::push_range("Update Sprites");
        s_shaders.getShader(EnemiesShaderId::WriteCommandSprites).use();
        glDispatchCompute(1, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_COMMAND_BARRIER_BIT);
        glCheckError();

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

        s_shaders.getShader(EnemiesShaderId::UpdateSprite).setUniform("u_dt", dt);
        s_shaders.getShader(EnemiesShaderId::UpdateSprite).use();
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
        s_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_indirect_draw_command_buffer.bind(GlBufferType::SSBO, AGENT_DRAW_DISPATCH_BUFFER_BINDING);
        s_indirect_dispatch_update_command_buffer.bind(GlBufferType::SSBO, AGENT_COMMAND_DISPATCH_BUFFER_BINDING);
        s_shaders.getShader(EnemiesShaderId::WriteCommand).use();
        glDispatchCompute(1, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_COMMAND_BARRIER_BIT);
        glCheckError();
        //! zero the out buffer
        s_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_alive_out_ssbo.setData(
            4,
            &ZERO,
            0);

        //! zero the collision grid
        s_collision_grid_ssbo.bind(COLLISION_GRID_BUFFER_BINDING);
        s_shaders.getShader(EnemiesShaderId::ZeroGrid).use();
        glDispatchCompute(COLLISION_GRID_SIZE * COLLISION_GRID_SIZE / 64, 1, 1);

        //! zero the combat grid
        s_combat_grid_ssbo.bind(COMBAT_GRID_BUFFER_BINDING);
        s_shaders.getShader(EnemiesShaderId::ZeroCombatGrid).use();
        glDispatchCompute(COMBAT_GRID_SIZE * COMBAT_GRID_SIZE / 64, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

        //! bind the command dispatch buffer containing alive agents count
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());

        //! Agents Distribute on Grid
        nvtx3::push_range("Distribute On Grid");
        ShaderProgram &distribute_on_grid_shader = s_shaders.getShader(EnemiesShaderId::DistributeOnGrid);
        distribute_on_grid_shader.use();
        glDispatchComputeIndirect(AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
        nvtx3::pop_range();
    }
    void updateAgents(float dt)
    {
        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_collision_grid_ssbo.bind(COLLISION_GRID_BUFFER_BINDING);
        s_combat_grid_ssbo.bind(COMBAT_GRID_BUFFER_BINDING);
        s_status_effects_array_ssbo.bind(STATUS_EFFECTS_ARRAY_BUFFER_BINDING);
        //! bind the command dispatch buffer containing alive agents count
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());

        //! Agents Target update
        nvtx3::push_range("Find Targets");
        s_shaders.getShader(EnemiesShaderId::FindTarget).use();
        glDispatchComputeIndirect(AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
        nvtx3::pop_range();

        //! Agents Update Step
        pathfinding::getPathfindingGridBuffer().bind(PATHFINDING_GRID_BUFFER_BINDING);
        pathfinding::getPathfindingGridDimensionUniform().bind(BFS_GRID_DIMENSIONS_UNIFORM_BINDING);
        // nvtx3::push_range("Navigate agents");
        // s_shaders.getShader(EnemiesShaderId::NavigateAgents).setUniform("u_dt", dt);
        // s_shaders.getShader(EnemiesShaderId::NavigateAgents).setUniform("u_slow", s_simulation_properties.m_slow);
        // s_shaders.getShader(EnemiesShaderId::NavigateAgents).use();
        // glDispatchComputeIndirect(AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        // glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        // nvtx3::pop_range();

        // nvtx3::push_range("Collide agents");
        // s_shaders.getShader(EnemiesShaderId::CollideAgents).setUniform("u_dt", dt);
        // s_shaders.getShader(EnemiesShaderId::CollideAgents).setUniform("u_repulsion", s_simulation_properties.m_repulsion_force);
        // s_shaders.getShader(EnemiesShaderId::CollideAgents).setUniform("u_slow", s_simulation_properties.m_slow);
        // s_shaders.getShader(EnemiesShaderId::CollideAgents).use();
        // glDispatchComputeIndirect(AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        // glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        // nvtx3::pop_range();

        nvtx3::push_range("Update Step");
        s_new_projectiles_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
        s_status_effects_array_ssbo.bind(STATUS_EFFECTS_ARRAY_BUFFER_BINDING);
        glCheckError();
        ShaderProgram &simulate_particles_shader = s_shaders.getShader(EnemiesShaderId::UpdateAgents);
        simulate_particles_shader.setUniform("u_slow", s_simulation_properties.m_slow);
        simulate_particles_shader.setUniform("u_repulsion", s_simulation_properties.m_repulsion_force);
        simulate_particles_shader.setUniform("u_max_vel", s_simulation_properties.m_max_particle_vel);
        simulate_particles_shader.setUniform("u_max_acc", s_simulation_properties.m_max_particle_acc);
        simulate_particles_shader.setUniform("u_dt", dt);
        simulate_particles_shader.use();
        glDispatchComputeIndirect(AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        nvtx3::pop_range();

        nvtx3::push_range("Constraints Map");
        s_shaders.getShader(EnemiesShaderId::ConstraintAgentsMap).setUniform("u_dt", dt);
        s_shaders.getShader(EnemiesShaderId::ConstraintAgentsMap).setUniform("u_max_vel", s_simulation_properties.m_max_particle_vel);
        s_shaders.getShader(EnemiesShaderId::ConstraintAgentsMap).use();
        glDispatchComputeIndirect(AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        nvtx3::pop_range();

        //! Agents Verlet intergration
        nvtx3::push_range("Integrate");
        glCheckError();
        ShaderProgram &verlet_shader = s_shaders.getShader(EnemiesShaderId::VerletPosIntegration);
        verlet_shader.setUniform("u_dt", dt);
        verlet_shader.use();
        glDispatchComputeIndirect(AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glCheckError();
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        nvtx3::pop_range();
    }

    void postupdateAgents(float dt)
    {
        //! bind the command dispatch buffer containing alive agents count
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());

        //! Agents Death
        nvtx3::push_range("Kill Agents");
        particles::s_new_particle_spawners.bind(PARTICLE_SPAWNERS_IN_BUFFER_BINDING);
        s_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        //! zero alive_out buffer before writing alive agents into it
        ShaderProgram &kill_entities_shader = s_shaders.getShader(EnemiesShaderId::KillAgents);
        kill_entities_shader.use();
        glDispatchComputeIndirect(AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        nvtx3::pop_range();

        glCopyNamedBufferSubData(
            s_new_agents_ssbo.getHandle(),
            s_indirect_dispatch_update_command_buffer.getHandle(),
            0,
            NEW_AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET + offsetof(ComputeDispatchCommand, x),
            4);

        s_sprite_comps_array_ssbo.bind(SPRITE_COMPS_ARRAY_BUFFER_BINDING);
        s_sprite_comps_alive_out_ssbo.bind(SPRITES_ALIVE_OUT_BUFFER_BINDING);
        s_new_agents_ssbo.bind(NEW_AGENTS_BUFFER_BINDING);
        s_shaders.getShader(EnemiesShaderId::SpawnAgents).use();
        glDispatchComputeIndirect(NEW_AGENTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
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
        s_indirect_dispatch_update_command_buffer.bind(GlBufferType::SSBO, AGENT_COMMAND_DISPATCH_BUFFER_BINDING);
        s_shaders.getShader(EnemiesShaderId::WriteCommandLights).use();
        glDispatchCompute(1, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_COMMAND_BARRIER_BIT);
        glCheckError();
    }
    void updateLights(float dt)
    {
        s_lights_array_ssbo.bind(LIGHTS_ARRAY_BUFFER_BINDING);
        s_lights_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_lights_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);

        //! bind the command dispatch buffer containing alive agents count
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());

        //! Agents Update Step
        nvtx3::push_range("Update Lights");
        s_shaders.getShader(EnemiesShaderId::UpdateLights).setUniform("u_dt", dt);
        s_shaders.getShader(EnemiesShaderId::UpdateLights).use();
        glDispatchComputeIndirect(LIGHTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
        nvtx3::pop_range();
    }
    void postupdateLights(float dt)
    {
        glCopyNamedBufferSubData(
            s_new_lights_ssbo.getHandle(),
            s_indirect_dispatch_update_command_buffer.getHandle(),
            0,
            NEW_LIGHTS_COMMAND_DISPATCH_BUFFER_OFFSET + offsetof(ComputeDispatchCommand, x),
            4);
        s_new_lights_ssbo.bind(NEW_LIGHTS_BUFFER_BINDING);
        s_lights_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_lights_array_ssbo.bind(LIGHTS_ARRAY_BUFFER_BINDING);
        s_shaders.getShader(EnemiesShaderId::SpawnLights).use();
        glDispatchComputeIndirect(NEW_LIGHTS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
    }

    void preupdateSpawners(float dt)
    {
        //! zero alive_out buffer
        s_spawners_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_spawners_alive_out_ssbo.setData(
            4,
            &ZERO,
            0);
        //! update new_spawners buffer with data from CPU
        s_new_spawners_ssbo.bind(NEW_SPAWNERS_BUFFER_BINDING);
        s_new_spawners_ssbo.setData(16 + s_new_spawners_gpu_data.count * sizeof(NewSpawnersGPU::Data),
                                    &s_new_spawners_gpu_data,
                                    0);

        //! update command buffers --> shaders will be called alive_in_count times
        s_spawners_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_indirect_dispatch_update_command_buffer.bind(GlBufferType::SSBO, AGENT_COMMAND_DISPATCH_BUFFER_BINDING);
        s_shaders.getShader(EnemiesShaderId::WriteCommandSpawners).use();
        glDispatchCompute(1, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_COMMAND_BARRIER_BIT);
        glCheckError();

        //! bind the command dispatch buffer containing alive agents count
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());

        //! Agents Update Step
        nvtx3::push_range("Distribute Spawners On Grid");
        s_combat_grid_ssbo.bind(COMBAT_GRID_BUFFER_BINDING);
        s_collision_grid_ssbo.bind(COLLISION_GRID_BUFFER_BINDING);
        s_shaders.getShader(EnemiesShaderId::DistributeOnGridSpawners).use();
        glDispatchComputeIndirect(SPAWNERS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
        nvtx3::pop_range();
    }
    void updateSpawners(float dt)
    {
        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_spawners_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_spawners_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_combat_grid_ssbo.bind(COMBAT_GRID_BUFFER_BINDING);
        s_new_agents_ssbo.bind(NEW_AGENTS_BUFFER_BINDING);

        //! bind the command dispatch buffer containing alive agents count
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());

        //! Agents Update Step
        nvtx3::push_range("Update Spawners");
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, render::s_map_ssbo);
        s_shaders.getShader(EnemiesShaderId::UpdateSpawners).setUniform("u_dt", dt);
        s_shaders.getShader(EnemiesShaderId::UpdateSpawners).use();
        glDispatchComputeIndirect(SPAWNERS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
        nvtx3::pop_range();
    }
    void postupdateSpawners(float dt)
    {
        s_sprite_comps_array_ssbo.bind(SPRITE_COMPS_ARRAY_BUFFER_BINDING);
        s_sprite_comps_alive_out_ssbo.bind(SPRITES_ALIVE_OUT_BUFFER_BINDING);
        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_new_spawners_ssbo.bind(NEW_SPAWNERS_BUFFER_BINDING);
        s_spawners_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_shaders.getShader(EnemiesShaderId::SpawnSpawners).use();
        glDispatchCompute(s_new_spawners_gpu_data.count, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        //! spawners are never updated from GPU (for now at least so we know exactly here how many will be spawned)
        s_new_spawners_gpu_data.count = 0;
        glCheckError();
    }

    void preupdateTowers(float dt)
    {
        //! zero alive_out buffer
        s_alive_towers_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_alive_towers_out_ssbo.setData(
            4,
            &ZERO,
            0);
        //! update new_towers buffer with data from CPU
        s_new_towers_ssbo.bind(NEW_AGENTS_BUFFER_BINDING);
        s_new_towers_ssbo.setData(16 + s_new_towers_gpu_data.count * sizeof(NewTowersGPU::NewTowerData),
                                  &s_new_towers_gpu_data,
                                  0);

        //! update command buffers --> shaders will be called alive_in_count times
        s_alive_towers_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_indirect_draw_command_buffer.bind(GlBufferType::SSBO, AGENT_DRAW_DISPATCH_BUFFER_BINDING);
        s_indirect_dispatch_update_command_buffer.bind(GlBufferType::SSBO, AGENT_COMMAND_DISPATCH_BUFFER_BINDING);
        s_shaders.getShader(EnemiesShaderId::WriteCommandTowers).use();
        glDispatchCompute(1, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_COMMAND_BARRIER_BIT);
        glCheckError();

        //! bind the command dispatch buffer containing alive agents count
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());

        //! Agents Update Step
        nvtx3::push_range("Distribute Towers On Grid");
        s_combat_grid_ssbo.bind(COMBAT_GRID_BUFFER_BINDING);
        s_collision_grid_ssbo.bind(COLLISION_GRID_BUFFER_BINDING);
        s_shaders.getShader(EnemiesShaderId::DistributeOnGridTowers).use();
        glDispatchComputeIndirect(TOWERS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
        nvtx3::pop_range();
    }
    void updateTowers(float dt)
    {
        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_alive_towers_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_alive_towers_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_combat_grid_ssbo.bind(COMBAT_GRID_BUFFER_BINDING);
        s_new_projectiles_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);

        //! bind the command dispatch buffer containing alive agents count
        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());

        //! Agents Update Step
        nvtx3::push_range("Update Towers");
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, render::s_map_ssbo);
        ShaderProgram &simulate_particles_shader = s_shaders.getShader(EnemiesShaderId::UpdateTowers);
        simulate_particles_shader.setUniform("u_dt", dt);
        simulate_particles_shader.use();
        glDispatchComputeIndirect(TOWERS_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();
        nvtx3::pop_range();
    }
    void postupdateTowers(float dt)
    {
        s_sprite_comps_array_ssbo.bind(SPRITE_COMPS_ARRAY_BUFFER_BINDING);
        s_sprite_comps_alive_out_ssbo.bind(SPRITES_ALIVE_OUT_BUFFER_BINDING);
        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_new_towers_ssbo.bind(NEW_AGENTS_BUFFER_BINDING);
        s_alive_towers_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_new_lights_ssbo.bind(NEW_LIGHTS_BUFFER_BINDING);
        s_indirect_dispatch_update_command_buffer.bind(GlBufferType::SSBO, AGENT_COMMAND_DISPATCH_BUFFER_BINDING);
        s_shaders.getShader(EnemiesShaderId::SpawnTowers).use();
        glDispatchCompute(s_new_towers_gpu_data.count, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        //! towers are never updated from GPU (for now at least so we know exactly here how many will be spawned)
        s_new_towers_gpu_data.count = 0;
        glCheckError();
    }

    void preupdateProjectiles(float dt)
    {
        s_projectiles_array_ssbo.bind(PROJECTILES_ARRAY_BUFFER_BINDING);
        s_alive_projectiles_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_alive_projectiles_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_new_projectiles_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);

        s_indirect_dispatch_update_command_buffer.bind(GlBufferType::SSBO, AGENT_COMMAND_DISPATCH_BUFFER_BINDING);
        //! Projectiles Write Command
        s_shaders.getShader(EnemiesShaderId::WriteCommandProjectiles).use();
        glDispatchCompute(1, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_COMMAND_BARRIER_BIT);
        glCheckError();

        s_alive_projectiles_out_ssbo.setData(
            4,
            &ZERO,
            0);

        //! send new projectiles from CPU to GPU
        s_new_projectiles_ssbo.setData(
            16 + s_new_projectiles_gpu_data.count * sizeof(ProjectileGPU),
            &s_new_projectiles_gpu_data,
            0);
        s_new_projectiles_gpu_data.count = 0;
    }

    void updateProjectiles(float dt)
    {
        //! Projectiles Spawn that have been written to NEW_PROJECTILES buffer
        s_projectiles_array_ssbo.bind(PROJECTILES_ARRAY_BUFFER_BINDING);
        s_alive_projectiles_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_alive_projectiles_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_new_status_effects_ssbo.bind(STATUS_EFFECTS_ALIVE_IN_BUFFER_BINDING);

        nvtx3::push_range("Update Step Projectiles");
        ShaderProgram &update_projectiles_shader = s_shaders.getShader(EnemiesShaderId::UpdateProjectiles);
        update_projectiles_shader.setUniform("u_dt", dt);
        update_projectiles_shader.use();
        glDispatchComputeIndirect(PROJECTILES_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        nvtx3::pop_range();
    }

    void postupdateProjectiles(float dt)
    {
        s_projectiles_array_ssbo.bind(PROJECTILES_ARRAY_BUFFER_BINDING);
        s_new_projectiles_ssbo.bind(NEW_PROJECTILES_BUFFER_BINDING);
        s_alive_projectiles_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);

        glBindBuffer(GL_DISPATCH_INDIRECT_BUFFER, s_indirect_dispatch_update_command_buffer.getHandle());
        //! update the command buffer
        glCopyNamedBufferSubData(
            s_new_projectiles_ssbo.getHandle(),
            s_indirect_dispatch_update_command_buffer.getHandle(),
            0,
            NEW_PROJECTILES_COMMAND_DISPATCH_BUFFER_OFFSET + offsetof(ComputeDispatchCommand, x),
            4);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_COMMAND_BARRIER_BIT);
        //! spawn projectiles from GPU
        s_shaders.getShader(EnemiesShaderId::SpawnProjectiles).use();
        glDispatchComputeIndirect(NEW_PROJECTILES_COMMAND_DISPATCH_BUFFER_OFFSET);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        glCheckError();

        //! write draw command for projectiles
        glCopyNamedBufferSubData(
            s_alive_projectiles_out_ssbo.getHandle(),
            s_indirect_draw_command_buffer.getHandle(),
            0,
            PROJECTILES_DRAW_DISPATCH_BUFFER_OFFSET + offsetof(DrawDispatchCommand, instance_count),
            4);
        glCheckError();
    }

    void draw(Renderer &window, LayersHolder &layers, Assets &assets)
    {

        using bf = BlendFactor;
        BlendParams bp = {
            bf::One,
            bf::OneMinusSrcAlpha,
            bf::One,
            bf::OneMinusSrcAlpha,
        };
        setBlendParams(bp);
        window.getTarget().bind();
        glViewport(0,
                   0,
                   window.getTargetSize().x,
                   window.getTargetSize().y);

        // ShaderProgram &draw_enemy_shader = s_shaders.getShader(EnemiesShaderId::DrawEnemy);
        // draw_enemy_shader.setUniform("u_view_projection", getMatrix(window.m_view));
        // draw_enemy_shader.use();

        s_indirect_draw_command_buffer.bind();

        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        // glBindVertexArray(s_particles_vao);
        // glDrawArraysIndirect(GL_TRIANGLES, (void *)AGENTS_DRAW_DISPATCH_BUFFER_OFFSET);

        if (s_show_targets)
        {
            ShaderProgram &draw_target_line_shader = s_shaders.getShader(EnemiesShaderId::DrawTargetLine);
            draw_target_line_shader.setUniform("u_view_projection", getMatrix(window.m_view));
            draw_target_line_shader.use();
            glDrawArraysIndirect(GL_TRIANGLES, (void *)AGENTS_DRAW_DISPATCH_BUFFER_OFFSET);
        }

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ALIVE_IN_BUFFER_BINDING, 0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, AGENTS_ARRAY_BUFFER_BINDING, 0);
        glBindVertexArray(0);

        layers.getCanvas("Bloom").getTarget().bind();
        glCopyNamedBufferSubData(
            s_alive_projectiles_in_ssbo.getHandle(),
            s_indirect_draw_command_buffer.getHandle(),
            0,
            PROJECTILES_DRAW_DISPATCH_BUFFER_OFFSET + offsetof(DrawDispatchCommand, instance_count),
            4);
        s_projectiles_array_ssbo.bind(PROJECTILES_ARRAY_BUFFER_BINDING);
        s_alive_projectiles_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        ShaderProgram &projectile_shader = s_shaders.getShader(EnemiesShaderId::DrawProjectile);
        projectile_shader.setUniform("u_view_projection", getMatrix(window.m_view));
        projectile_shader.use();
        glBindVertexArray(s_particles_vao);
        glDrawArraysIndirect(GL_TRIANGLES, (void *)PROJECTILES_DRAW_DISPATCH_BUFFER_OFFSET);

        window.getTarget().bind();
        // glCopyNamedBufferSubData(
        //     s_alive_towers_in_ssbo.getHandle(),
        //     s_indirect_draw_command_buffer.getHandle(),
        //     0,
        //     TOWERS_DRAW_DISPATCH_BUFFER_OFFSET + offsetof(DrawDispatchCommand, instance_count),
        //     4);
        // s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        // s_alive_towers_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        // s_sprite_atlas_ubo.bind(TOWERS_TILE_ATLAS_UNIFORM_BINDING);
        // assets.atlases.getTexture(TextureId::GameThings).bind();
        // ShaderProgram &tower_shader = s_shaders.getShader(EnemiesShaderId::DrawTower);
        // tower_shader.setUniform("u_view_projection", getMatrix(window.m_view));
        // tower_shader.use();
        // glBindVertexArray(s_particles_vao);
        // glDrawArraysIndirect(GL_TRIANGLES, (void *)TOWERS_DRAW_DISPATCH_BUFFER_OFFSET);

        s_sprite_comps_array_ssbo.bind(SPRITE_COMPS_ARRAY_BUFFER_BINDING);
        s_sprite_comps_alive_in_ssbo.bind(SPRITES_ALIVE_IN_BUFFER_BINDING);
        s_sprite_atlas_ubo.bind(TOWERS_TILE_ATLAS_UNIFORM_BINDING);
        assets.atlases.getTexture(TextureId::GameThings).bind();
        s_shaders.getShader(EnemiesShaderId::DrawSprite).setUniform("u_view_projection", getMatrix(window.m_view));
        s_shaders.getShader(EnemiesShaderId::DrawSprite).use();
        glDrawArraysIndirect(GL_TRIANGLES, (void *)SPRITES_DRAW_DISPATCH_BUFFER_OFFSET);

        glCopyNamedBufferSubData(
            s_area_effects_alive_in_ssbo.getHandle(),
            s_indirect_draw_command_buffer.getHandle(),
            0,
            AREA_EFFECTS_DRAW_DISPATCH_BUFFER_OFFSET + offsetof(DrawDispatchCommand, instance_count),
            4);
        s_area_effects_array_ssbo.bind(AREA_EFFECTS_ARRAY_BUFFER_BINDING);
        s_area_effects_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_shaders.getShader(EnemiesShaderId::DrawAreaEffect).setUniform("u_view_projection", getMatrix(window.m_view));
        s_shaders.getShader(EnemiesShaderId::DrawAreaEffect).use();
        glDrawArraysIndirect(GL_TRIANGLES, (void *)(AREA_EFFECTS_DRAW_DISPATCH_BUFFER_OFFSET));

        if (g_draw_collision_grid)
        {
            s_collision_grid_ssbo.bind(COLLISION_GRID_BUFFER_BINDING);
            s_collision_grid_dimensions_ubo.bind(COLLISION_GRID_DIMENSIONS_UNIFORM_BINDING);
            s_shaders.getShader(EnemiesShaderId::DrawCollisionGrid).setUniform("u_view_projection", getMatrix(window.m_view));
            s_shaders.getShader(EnemiesShaderId::DrawCollisionGrid).use();
            glDrawArraysInstanced(GL_TRIANGLES, 0, 6, COLLISION_GRID_SIZE * COLLISION_GRID_SIZE);
        }

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, ALIVE_IN_BUFFER_BINDING, 0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, AGENTS_ARRAY_BUFFER_BINDING, 0);
        glBindBuffer(GL_DRAW_INDIRECT_BUFFER, 0);
        glBindVertexArray(0);
    }

    void drawLights()
    {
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
        View light_buffer_view = render::getLightBufferView();
        s_lights_array_ssbo.bind(LIGHTS_ARRAY_BUFFER_BINDING);
        s_lights_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_shaders.getShader(EnemiesShaderId::DrawLight).setUniform("u_view_projection", getMatrix(light_buffer_view));
        s_shaders.getShader(EnemiesShaderId::DrawLight).use();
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
    }

    void setAgentPos(uint32_t entity_id, Vec2 pos, Vec2 vel, Vec2 orient)
    {
        std::size_t pos_offset = offsetof(AgentsDataGPU, agents) + entity_id * sizeof(AgentGPU) + offsetof(AgentGPU, pos);
        std::size_t vel_offset = offsetof(AgentsDataGPU, agents) + entity_id * sizeof(AgentGPU) + offsetof(AgentGPU, vel);
        std::size_t orient_offset = offsetof(AgentsDataGPU, agents) + entity_id * sizeof(AgentGPU) + offsetof(AgentGPU, orient);
        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_agents_array_ssbo.setData(sizeof(AgentGPU::pos),
                                    &pos,
                                    pos_offset);
        s_agents_array_ssbo.setData(sizeof(AgentGPU::vel),
                                    &vel,
                                    vel_offset);
        s_agents_array_ssbo.setData(sizeof(AgentGPU::orient),
                                    &orient,
                                    orient_offset);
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
        std::copy(
            begin(projectiles),
            end(projectiles),
            begin(s_new_projectiles_gpu_data.new_projectiles) + s_new_projectiles_gpu_data.count);
        s_new_projectiles_gpu_data.count += projectiles.size();
    }
    void addEnemies(Vec2 pos, float region_size, AgentGPU prototype, int count)
    {
        std::vector<Vec2> spawn_positions;
        spawn_positions.reserve(count);
        int added_count = 0;
        int old_count = s_new_agents_gpu_data.count;
        for (int i = 0; i < count; ++i)
        {
            Vec2 spawn_pos = pos + utils::randomPosInBox({-region_size / 2.f}, {region_size});
            AgentGPU p = prototype;
            p.pos = spawn_pos;
            bool no_overlap =
                std::none_of(begin(spawn_positions), end(spawn_positions), [spawn_pos, prototype](Vec2 pos)
                             { return utils::dot(pos - spawn_pos, pos - spawn_pos) <= prototype.radius * prototype.radius; });
            if (tileAt(p.pos).type == TileType::None && no_overlap)
            {
                s_new_agents_gpu_data.new_agents.at(old_count + added_count) = p;
                spawn_positions.push_back(spawn_pos);
                added_count++;
            }
        }

        g_entity_count += added_count;
        s_new_agents_gpu_data.count += added_count;
    }

    void eraseEnemy(uint32_t id)
    {
        int array_offset = offsetof(AgentsDataGPU, agents);
        int entity_hp_offset = array_offset + id * sizeof(AgentGPU) + offsetof(AgentGPU, health);
        float zero_hp = -1.f;

        s_agents_array_ssbo.bind(AGENTS_ARRAY_BUFFER_BINDING);
        s_agents_array_ssbo.setData(sizeof(float), &zero_hp, entity_hp_offset);
        glCheckError();
        s_agents_array_ssbo.unbind();
    }

    void clearEnemies()
    {
        s_alive_in_ssbo.bind(ALIVE_IN_BUFFER_BINDING);
        s_alive_in_ssbo.setData(sizeof(uint32_t), &ZERO, 0);
        s_alive_in_ssbo.unbind();

        s_alive_out_ssbo.bind(ALIVE_OUT_BUFFER_BINDING);
        s_alive_out_ssbo.setData(sizeof(uint32_t), &ZERO, 0);
        s_alive_out_ssbo.unbind();
    }

    void insertTower(TowerGPU tower, AgentGPU agent)
    {
        s_new_towers_gpu_data.new_towers[s_new_towers_gpu_data.count] = {
            .entity = agent,
            .component = tower,
        };
        s_new_towers_gpu_data.count++;
    }

    void insertSpawner(SpawnerGPU spawner, AgentGPU agent)
    {
        s_new_spawners_gpu_data.new_spawners[s_new_spawners_gpu_data.count] = {
            .entity = agent,
            .component = spawner,
        };
        s_new_spawners_gpu_data.count++;
    }

    void parseEvents()
    {
        uint32_t prev_index = (s_current_queue_index + s_event_queue_resources.size() - 3) % s_event_queue_resources.size();
        EventQueueResources &queue_resources = s_event_queue_resources[prev_index];
        if (!queue_resources.readback_fence)
        {
            return;
        }

        GLenum status = glClientWaitSync(queue_resources.readback_fence,
                                         GL_SYNC_FLUSH_COMMANDS_BIT,
                                         0);
        glCheckError();
        if (status == GL_ALREADY_SIGNALED || status == GL_CONDITION_SATISFIED)
        {
            // Because we used GL_MAP_COHERENT_BIT, the data is automatically visible
            // to the CPU without needing to call an unmap or flush function.
            glDeleteSync(queue_resources.readback_fence);
        }
        else
        {
            return;
        }

        EventQueueGPU &event_queue = *queue_resources.mapped_data;
        uint32_t event_count = event_queue.last >= event_queue.first
                                   ? event_queue.last - event_queue.first
                                   : event_queue.events.size() - (event_queue.first - event_queue.last);
        for (uint32_t event_id = 0; event_id < event_count; ++event_id)
        {
            uint32_t i = (event_queue.first + event_id) % ((uint32_t)event_queue.events.size());
            EventGPU event = event_queue.events[i];
            SoundSystem::play(utils::randomValue(std::vector<std::string>{"Pop0", "Pop1", "Pop2"}));
        }
        g_entity_count = event_queue.padding1;
        event_queue.first = event_queue.last;
    }

    void insertAreaEffect(AreaEffectGPU effect)
    {
        s_new_area_effects.area_effects[s_new_area_effects.count] = effect;
        s_new_area_effects.count++;
    }

    void recompileShaders()
    {
        s_shaders.refresh();
    }

} //! namespace agents