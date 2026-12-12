#pragma once

#include <filesystem>
#include <unordered_set>

#include "VertexArrayObject.h"
#include "Buffer.h"

#include "Screen.h"
#include "DrawLayer.h"
#include "Assets.h"
#include "Utils/Scheduler.h"
#include "PostOffice.h"
#include "Layout.h"
#include "UIElements.h"
#include "Assets.h"
#include "Editor.h"
#include "Camera.h"
#include "Camera3D.h"
#include "Layout.h"

enum class FixedAxis
{
};

struct MapEdit
{
    utils::Vector2u rect_size = {2};
    TileType tile_type = TileType::Rock;
    TeamId team_id = PLAYER_TEAM_ID;
    bool brush_on = false;
    bool draw_brush = true;
    bool draw_grid = true;
    bool fixed_movement = false;
    utils::Vector2f fixed_movement_dir;
    utils::Vector2f fixed_movement_start_pos;
};

class EditorScreen : public Screen
{
public:
    EditorScreen(Renderer &window,
                 Assets &assets,
                 PostOffice &messenger,
                 const std::filesystem::path game_save_file);

    void handleEvent(const SDL_Event &event) final;
    void update(float dt) final;
    void draw(Renderer &window) final;
    void activate() override;

private:
    void drawImGuiUI();
    void makeUI();

    void handleMouseUpEvent(const SDL_MouseButtonEvent &mouse);
    void handleMouseDownEvent(const SDL_MouseButtonEvent &mouse);
    bool selectSpawnWaveEventAt(Vec2 mouse_pos);
    void updateSpawnWaveEventDrag(Vec2 mouse_pos);
    void handleMouseMotion(const SDL_MouseMotionEvent &motion);
    void handleKeyDownEvent(const SDL_KeyboardEvent &key);
    void handleKeyUpEvent(const SDL_KeyboardEvent &key);
    void handleWheelEvent(const SDL_MouseWheelEvent &wheel);

    void drawWorld(Renderer &window);
    void drawEventControlState(Renderer &window);
    void drawSpawnWaveEvents(Renderer &window);
    void drawMapControlState(Renderer &window);
    void drawMapGrid(Renderer &window);

    void resetCameraToMap();
    void moveCamera(float dt);
    void clearMap();
    void extractEdgesAndInitializeHeight(Map &map);
    void showEdgeTiles(Map &map);

    std::size_t selectMapSlot(Vec2 mouse_pos);
    bool eventSelected();

    void createBorders();
    Vec2 getMousePos() const;

private:
    PostOffice &m_messenger;
    Assets &m_assets;
    Renderer &m_window;
    LayersHolder m_layers;

    Scheduler m_scheduler;

    Color m_background_color = {0, 0, 0, 1};

    std::string m_map_filename = "map0.dat";
    std::string m_game_savefile_name = "game0";
    std::filesystem::path m_game_savefile_path;

    std::size_t m_selected_map_slot_id = 0;
    std::size_t m_selected_map_unit_id = 0;

    int m_selected_flowfield_id = 0;

    enum class ControlState
    {
        Map,
        Flowfield,
        Event,
    } m_control_state = ControlState::Map;

    //! editor stuff
    bool m_editing_map = false;
    MapEdit m_map_edit;
    BuildingType m_selected_building_type;

    bool m_add_flowfield_target = false;
    bool m_draw_flowfield = false;

    utils::Vector2u m_selected_map_size = {4, 4};

    uint32_t m_team_id_selected = 0u;
    inline static constexpr std::size_t NULL_MAP_SLOT = std::numeric_limits<std::size_t>::max();
    std::size_t m_selected_mapslot_index = NULL_MAP_SLOT;
    int m_selected_spawner_id = 0;
    GameData data;
    std::vector<TileCoord> m_edge_tiles;
    std::vector<std::pair<TileCoord, Tile>> m_edge_tiles2;
    ;

    inline static constexpr std::size_t NULL_EVENT_INDEX = std::numeric_limits<std::size_t>::max();
    std::size_t m_selected_event_index = NULL_EVENT_INDEX;
    std::size_t m_selected_gameplay_event_type_index = 0lu;
    GameplayEvent m_new_event;
    bool m_event_pos_selecting = false;
    bool m_dragging_spawn_wave_event = false;
    Vec2 m_spawn_wave_drag_offset = {0.f};

    std::unordered_set<uint32_t> m_selected_tile_ids;

    Camera m_camera;
    Camera3D m_camera3;

    float m_light_dist_factor = 1.f;
    glm::vec3 m_light_dir = {1, 1, 0};

    ui::UI m_ui;

    uint32_t m_height_selected = 1u;

    struct BorderDrawProperties
    {
        float width = 0.003;
        float shader_width = 0.002;
        float corner_radius = 0.003;
        float smooth_width = shader_width;
        Color color = {0, 1, 1, 1};
    } m_border_properties;
    GlBuffer m_border_vertices_vbo;
    VertexArrayObject m_border_vertices_vao;
    
    bool m_3d = true;
    
    TileDir m_selected_platform_dir = TileDir::Up;
    
};
