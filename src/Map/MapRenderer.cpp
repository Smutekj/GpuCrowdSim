#include "MapRenderer.h"

#include <IncludesGl.h>
#include <Renderer.h>
#include <Shader.h>
#include <ViewMatrix.h>
#include <PostEffects.h>
#include <Rectangle.h>
#include <Buffer.h>
#include <VertexArrayObject.h>

#include "Utils/TimingsTree.h"
#include "Assets.h"
#include "Camera3D.h"
#include "serializers.h"
#include "../Resources/Shaders/map/commonBindings.h"

#include <glm/gtx/quaternion.hpp>

namespace render
{
    GLuint s_map_ssbo = 0;
    GLuint s_tile_vbo = 0;
    GLuint s_tile_vao = 0;
    GLuint s_tileset_ubo = 0;

    std::array<Rectf, (int)TileType::Count> g_tile_atlas;

    //! shadows
    float g_drop_shadow_offset = TILE_DIM * 0.00f;
    float g_shadow_color_factor = 0.3f;
    Color g_ground_color = {0.1, 0.1, 0.1};
    Color g_wall_color = {0.2, 0.2, 0.3};
    //! light stuff
    LightProperties s_light_properties;
    inline constexpr static int LIGHT_TILES_PER_CHUNK_TILE = 2;
    inline constexpr static float LIGHT_GRID_TILE_DIM = TILE_DIM / LIGHT_TILES_PER_CHUNK_TILE;
    inline constexpr static ChunkId LIGHT_CHUNK_COUNT = CHUNKS_IN_MAP_COUNT;
    inline constexpr static ChunkId LIGHT_GRID_SIZE = LIGHT_TILES_PER_CHUNK_TILE * CHUNK_SIZE * LIGHT_CHUNK_COUNT;

    std::unique_ptr<FrameBuffer> s_environment_buffer; //! contains info about pixels light permitivity
    std::unique_ptr<FrameBuffer> s_light_buffer1;
    std::unique_ptr<FrameBuffer> s_light_buffer2;
    std::unique_ptr<FrameBuffer> s_shadow_buffer;

    std::unique_ptr<ScreenSprite> s_screen_sprite;
    static bool s_map_initialized = false;

    ShaderProgramHolder s_shaders = ShaderProgramHolder(
        {
            std::filesystem::path{RESOURCES_DIR} / "Shaders/lygia/",
            std::filesystem::path{RESOURCES_DIR} / "Shaders/",
        });

    LightProperties::LightProperties()
        : absorptivity(30000.f),
          diffusivity(0.20f),
          ambient_light(Color{0., 0., 0., 0.1}),
          cutoff(0.0f),
          hardness(1.6f),
          simulation_iterations(2),
          shininess(0.1)
    {
    }

    static void initTileMap(Assets &assets);
    static void initLight(utils::Vector2u map_size);
    static void loadShaders();
    static void initGround();
    static bool isVisible(ChunkId chunk_id, const glm::mat4 &view_proj);

    void onMapSizeChanged(utils::Vector2u map_size)
    {
        initLight(map_size);
    }

    void init(Assets &assets, utils::Vector2u window_size)
    {
        if (s_map_initialized)
        {
            return;
        }
        loadShaders();
        initTileMap(assets);
        initGround();

        //! init shadows
        TextureOptions shadow_options;
        shadow_options.wrap_x = TexWrapParam::ClampEdge;
        shadow_options.wrap_y = TexWrapParam::ClampEdge;
        shadow_options.internal_format = TextureFormat::Depth24;
        shadow_options.format = TextureFormat::Depth;
        shadow_options.data_type = TextureDataTypes::Float;
        shadow_options.mag_param = TexMappingParam::Linear;
        shadow_options.min_param = TexMappingParam::Linear;
        s_shadow_buffer = std::make_unique<FrameBuffer>(window_size.x, window_size.y, shadow_options, 1, true);

        s_map_initialized = true;
    }

    void deinit()
    {
        s_environment_buffer.reset();
        s_light_buffer1.reset();
        s_light_buffer2.reset();
        s_shadow_buffer.reset();
        s_screen_sprite.reset();

        if (s_map_ssbo != 0)
        {
            glDeleteBuffers(1, &s_map_ssbo);
            s_map_ssbo = 0;
        }
        if (s_tile_vbo != 0)
        {
            glDeleteBuffers(1, &s_tile_vbo);
            s_tile_vbo = 0;
        }
        if (s_tile_vao != 0)
        {
            glDeleteVertexArrays(1, &s_tile_vao);
            s_tile_vao = 0;
        }
        if (s_tileset_ubo != 0)
        {
            glDeleteBuffers(1, &s_tileset_ubo);
            s_tileset_ubo = 0;
        }
        s_map_initialized = false;
    }

    void renderMapShadow(const Map &map,
                         Renderer &canvas,
                         Assets &assets,
                         const glm::mat4 &light_view_proj)
    {
        glPushDebugGroup(GL_DEBUG_SOURCE_APPLICATION, 0, sizeof("Shadows"), "Shadows");

        s_shaders.getShader(MapShaderId::TilesShadow).setUniform("u_view_projection", light_view_proj);

        s_shadow_buffer->bind();
        glClearDepth(1.f);
        glClear(GL_DEPTH_BUFFER_BIT);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LESS);

        //! update tile_ssbo but only for changed chunks
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, s_map_ssbo);
        for (std::size_t chunk_id : map.changed_chunk_ids)
        {
            std::size_t chunk_byte_size = sizeof(map.chunks[chunk_id]);
            glBufferSubData(GL_SHADER_STORAGE_BUFFER, chunk_byte_size * chunk_id, chunk_byte_size, map.chunks[chunk_id].tiles.data());
            glCheckError();
        }
        glBindVertexArray(s_tile_vao);
        glBindBuffer(GL_ARRAY_BUFFER, s_tile_vbo);
        glBindBufferBase(GL_UNIFORM_BUFFER, 3, s_tileset_ubo);
        glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(g_tile_atlas), g_tile_atlas.data());

        int count = 0;
        // for (std::size_t chunk_id = 0; chunk_id < map.chunks.size(); ++chunk_id)
        // {
        //     const MapChunk &chunk = map.chunks.at(chunk_id);

        //     if (!isVisible(chunk_id, light_view_proj))
        //     {
        //         continue;
        //     }
        s_shaders.getShader(MapShaderId::TilesShadow).use();
        glActiveTexture(GL_TEXTURE0 + 0);
        glBindTexture(GL_TEXTURE_2D, assets.atlases.getTexture(TextureId::TileSet).getHandle());
        glCheckError();
        glDrawArraysInstanced(GL_TRIANGLES, 0, 6, map.tilesCount());
        glCheckError();
        count++;
        // }

        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, 0);
        glBindBufferBase(GL_UNIFORM_BUFFER, 3, 0);

        glDisable(GL_DEPTH_TEST);
        glPopDebugGroup();
    }

    bool isVisible(ChunkId chunk_id, const glm::mat4 &view_proj)
    {
        uint32_t chunk_x = chunk_id % CHUNKS_IN_MAP_COUNT;
        uint32_t chunk_y = chunk_id / CHUNKS_IN_MAP_COUNT;
        Vec2 lower_left = Vec2{chunk_x * CHUNK_DIM, chunk_y * CHUNK_DIM};

        std::array<Vec2, 4> chunk_corners = {lower_left,
                                             lower_left + Vec2{CHUNK_DIM, 0.f},
                                             lower_left + Vec2{CHUNK_DIM, CHUNK_DIM},
                                             lower_left + Vec2{0.f, CHUNK_DIM}};
        auto camera = [&view_proj](Vec2 point) -> Vec2
        {
            glm::vec4 p = glm::vec4(point.x, point.y, 0., 1.);
            p = view_proj * p;
            return {p.x, p.y};
        };
        for (Vec2 &corner : chunk_corners)
        {
            corner = camera(corner);
        }

        auto x_less = [](auto &a, auto &b)
        { return a.x < b.x; };
        auto y_less = [](auto &a, auto &b)
        { return a.y < b.y; };
        float left_x = std::min_element(begin(chunk_corners), end(chunk_corners), x_less)->x;
        float right_x = std::max_element(begin(chunk_corners), end(chunk_corners), x_less)->x;
        float bot_y = std::min_element(begin(chunk_corners), end(chunk_corners), y_less)->y;
        float top_y = std::max_element(begin(chunk_corners), end(chunk_corners), y_less)->y;
        Rectf chunk_camera_bounds = {left_x, bot_y, right_x - left_x, top_y - bot_y};
        Rectf screen_bounds = {-1, -1, 2, 2};

        return chunk_camera_bounds.intersects(screen_bounds);
    }

    static glm::vec4 quatFromNormal(glm::vec3 n)
    {
        n = glm::normalize(n);
        glm::quat quat = glm::rotation(glm::vec3(0, 0, 1), n);
        return glm::vec4(quat.x, quat.y, quat.z, quat.w); // shortest-arc rotation
    }
    struct CornerInstance
    {
        uint8_t direction;
        uint8_t height;
    };
    struct QuadInstance
    {
        glm::vec3 center;
        glm::vec4 quat;
        glm::vec2 scale;
        uint32_t material = 0;
    };
    struct CubeInstance
    {
        glm::vec3 center;
        float height;
    };
    static std::vector<QuadInstance> s_wall_instances;
    static std::vector<glm::vec3> s_ground_vertices;
    static GlBuffer s_ground_vertices_vbo;
    static GlBuffer s_wall_instances_vbo;
    static GlBuffer s_wall_vertex_vbo;
    static VertexArrayObject s_ground_vao;
    static VertexArrayObject s_walls_vao;
    void constructGround(const Map &map)
    {
        s_wall_instances.clear();
        s_ground_vertices.clear();
        s_ground_vertices.resize(6. * (map.map_size.x) * (map.map_size.y));

        std::size_t i = 0u;
        auto do_cell = [&](const Map &map, TileCoord coord)
        {
            Tile tile = map.tileAt(coord);
            Vec2 center = centerPos(coord);

            Vec2 ur = center + TILE_DIM * Vec2{+1, +1} / 2.f;
            Vec2 ul = center + TILE_DIM * Vec2{-1, +1} / 2.f;
            Vec2 dr = center + TILE_DIM * Vec2{+1, -1} / 2.f;
            Vec2 dl = center + TILE_DIM * Vec2{-1, -1} / 2.f;

            constexpr float LEVEL_HEIGHT = TILE_DIM / 2.f;
            float cell_height = tile.height * LEVEL_HEIGHT;
            glm::vec3 ur2 = {ur.x, ur.y, 0.};
            glm::vec3 ul2 = {ul.x, ul.y, 0.};
            glm::vec3 dr2 = {dr.x, dr.y, 0.};
            glm::vec3 dl2 = {dl.x, dl.y, 0.};

            QuadInstance instance;
            instance.center = glm::vec3(center.x, center.y, tile.height * LEVEL_HEIGHT);
            glm::vec3 normal;
            if (isPlatform(tile))
            {
                Tile higher_tile = map.tileAt(coord, tile.dir);
                float platform_height = LEVEL_HEIGHT* ((float)higher_tile.height  - (float)tile.height);
                float PLATFORM_LENGTH = std::sqrt(platform_height * platform_height + TILE_DIM * TILE_DIM);
                instance.center.z += platform_height / 2.f;
                switch (tile.dir)
                {
                case TileDir::Left:
                    normal = glm::vec3(platform_height, 0, TILE_DIM);
                    instance.scale = glm::vec2(PLATFORM_LENGTH, TILE_DIM) / 2.f;
                    break;
                case TileDir::Right:
                    normal = glm::vec3(-platform_height, 0, TILE_DIM);
                    instance.scale = glm::vec2(PLATFORM_LENGTH, TILE_DIM) / 2.f;
                    break;
                case TileDir::Up:
                    normal = glm::vec3(0, -platform_height, TILE_DIM);
                    instance.scale = glm::vec2(TILE_DIM, PLATFORM_LENGTH) / 2.f;
                    break;
                case TileDir::Down:
                    normal = glm::vec3(0, +platform_height, TILE_DIM);
                    instance.scale = glm::vec2(TILE_DIM, PLATFORM_LENGTH) / 2.f;
                    break;
                default:
                    break;
                }
                instance.quat = quatFromNormal(glm::normalize(normal));
                instance.material = 3;
                s_wall_instances.push_back(instance);
            }
            else if (tile.height > 0)
            {
                normal = glm::vec3(0, 0, 1);
                instance.scale = glm::vec2(TILE_DIM, TILE_DIM) / 2.f;
                instance.material = tile.height == 0 ? 0 : 2;
                instance.quat = quatFromNormal(normal);
                s_wall_instances.push_back(instance);
            }

            // s_ground_vertices[6 * i + 0] = dl2;
            // s_ground_vertices[6 * i + 1] = dr2;
            // s_ground_vertices[6 * i + 2] = ul2;

            // s_ground_vertices[6 * i + 3] = ul2;
            // s_ground_vertices[6 * i + 4] = dr2;
            // s_ground_vertices[6 * i + 5] = ur2;
            // i++;

            //! do walls
            instance.material = 1;
            if (coord.x > 0)
            {
                Tile left_tile = map.tileAt(coord + TileCoord{-1, 0});
                if (left_tile.height > tile.height)
                {
                    instance.center = (dl2 + ul2) / 2.f + glm::vec3(0, 0, left_tile.height * LEVEL_HEIGHT) / 2.f;
                    instance.quat = quatFromNormal(glm::vec3(1, 0, 0));
                    instance.scale = glm::vec2(LEVEL_HEIGHT * left_tile.height, TILE_DIM) / 2.f;
                    s_wall_instances.push_back(instance);
                }
            }
            if (coord.x + 1 < map.map_size.x)
            {
                Tile left_tile = map.tileAt(coord + TileCoord{+1, 0});
                if (left_tile.height > tile.height)
                {
                    instance.center = (dr2 + ur2) / 2.f + glm::vec3(0, 0, left_tile.height * LEVEL_HEIGHT) / 2.f;
                    instance.quat = quatFromNormal(glm::vec3(-1, 0, 0));
                    instance.scale = glm::vec2(LEVEL_HEIGHT * left_tile.height, TILE_DIM) / 2.f;
                    s_wall_instances.push_back(instance);
                }
            }
            if (coord.y + 1 < map.map_size.y)
            {
                Tile left_tile = map.tileAt(coord + TileCoord{0, +1});
                if (left_tile.height > tile.height)
                {
                    instance.center = (ul2 + ur2) / 2.f + glm::vec3(0, 0, left_tile.height * LEVEL_HEIGHT) / 2.f;
                    instance.quat = quatFromNormal(glm::vec3(0, -1, 0));
                    instance.scale = glm::vec2(TILE_DIM, LEVEL_HEIGHT * left_tile.height) / 2.f;
                    s_wall_instances.push_back(instance);
                }
            }
            if (coord.y > 0)
            {
                Tile left_tile = map.tileAt(coord + TileCoord{0, -1});
                if (left_tile.height > tile.height)
                {
                    instance.center = (dr2 + dl2) / 2.f + glm::vec3(0, 0, left_tile.height * LEVEL_HEIGHT) / 2.f;
                    instance.quat = quatFromNormal(glm::vec3(0, 1, 0));
                    instance.scale = glm::vec2(TILE_DIM, LEVEL_HEIGHT * left_tile.height) / 2.f;
                    s_wall_instances.push_back(instance);
                }
            }
        };
        forEachTile(map, do_cell);

        //! send data to GPU
        s_wall_instances_vbo.setData(s_wall_instances.size() * sizeof(QuadInstance), s_wall_instances.data(), 0);
        glCheckError();
    }

    void initGround()
    {
        static std::array<glm::vec2, 6> QUAD = {
            glm::vec2{-1, -1},
            glm::vec2{+1, -1},
            glm::vec2{-1, +1},

            glm::vec2{-1, +1},
            glm::vec2{+1, -1},
            glm::vec2{+1, +1},
        };
        s_wall_vertex_vbo.initialize(GlBufferType::VBO, sizeof(QUAD), QUAD.data());
        s_wall_instances_vbo.initialize(GlBufferType::VBO, sizeof(QuadInstance) * WORLD_SIZE * WORLD_SIZE);
        VAOId id;
        id.vertex_attirbutes = {
            makeAttribute<glm::vec2>(),
        };
        id.vertex_size = sizeof(glm::vec2);
        id.instanced_attributes = {
            makeAttribute<decltype(QuadInstance::center)>(),
            makeAttribute<decltype(QuadInstance::quat)>(),
            makeAttribute<decltype(QuadInstance::scale)>(),
            makeAttribute<decltype(QuadInstance::material)>(),
        };
        id.instance_size = sizeof(QuadInstance);
        s_walls_vao.init(id, 0, s_wall_vertex_vbo.getHandle(), 0, s_wall_instances_vbo.getHandle());

        glCheckError();
    }

    void drawGround(RenderTarget &target, Assets &assets, const glm::mat4 &view_proj, const glm::mat4 &light_view)
    {
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LESS);
        target.bind();
        s_shaders.getShader(MapShaderId::Quad).setUniform("u_view_projection", view_proj);
        s_shaders.getShader(MapShaderId::Quad).use();
        s_walls_vao.bind();
        glDrawArraysInstanced(GL_TRIANGLES, 0, 6, s_wall_instances.size());
        glCheckError();

        glDisable(GL_DEPTH_TEST);
    }

    void renderMap(const Map &map,
                   Rectf bounds,
                   Renderer &canvas,
                   Assets &assets,
                   const glm::mat4 &view_proj,
                   const glm::mat4 &light_view)
    {
        glPushDebugGroup(GL_DEBUG_SOURCE_APPLICATION, 0, sizeof("Map Render"), "Map Render");

        s_shaders.getShader(MapShaderId::Tiles).setUniform("u_view_projection", view_proj);
        s_shaders.getShader(MapShaderId::Tiles).setUniform("u_light_view", light_view);

        s_shaders.getShader(MapShaderId::Ground).setUniform("u_view_projection", view_proj);
        s_shaders.getShader(MapShaderId::Ground).setUniform("u_light_view", light_view);

        canvas.getTarget().bind();
        BlendParams blend = {BlendFactor::One, BlendFactor::OneMinusSrcAlpha, BlendFactor::One, BlendFactor::OneMinusSrcAlpha};
        setBlendParams(blend);

        // glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(map.chunks), map.chunks.data());
        //! update tile_ssbo but only for changed chunks
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, s_map_ssbo);
        for (std::size_t chunk_id : map.changed_chunk_ids)
        {
            std::size_t chunk_byte_size = sizeof(map.chunks[chunk_id]);
            glBufferSubData(GL_SHADER_STORAGE_BUFFER, chunk_byte_size * chunk_id, chunk_byte_size, map.chunks[chunk_id].tiles.data());
            glCheckError();
        }
        glBindVertexArray(s_tile_vao);
        glBindBuffer(GL_ARRAY_BUFFER, s_tile_vbo);
        glBindBufferBase(GL_UNIFORM_BUFFER, 3, s_tileset_ubo);
        glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(g_tile_atlas), g_tile_atlas.data());
        glCheckError();

        //! draw ground frist then everything else

        s_shaders.getShader(MapShaderId::Ground).setUniform("u_ground_size", map.dim());
        s_shaders.getShader(MapShaderId::Ground).setUniform("u_ground_color", g_ground_color);
        s_shaders.getShader(MapShaderId::Ground).use();
        glActiveTexture(GL_TEXTURE0 + 0);
        glBindTexture(GL_TEXTURE_2D, assets.atlases.getTexture(TextureId::TileSet).getHandle());
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, s_shadow_buffer->getHandle());
        glCheckError();
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glCheckError();

        //! dropdown shadows (for 3d look)
        // for (std::size_t chunk_id = 0; chunk_id < map.chunks.size(); ++chunk_id)
        // {
        //     if (!isVisible(chunk_id, view_proj))
        //     {
        //         continue;
        //     }
        //! dropdown shadow of the map
        glActiveTexture(GL_TEXTURE0 + 0);
        glBindTexture(GL_TEXTURE_2D, assets.atlases.getTexture(TextureId::TileSet).getHandle());
        s_shaders.getShader(MapShaderId::Tiles).setUniform("u_color_factor", g_shadow_color_factor);
        s_shaders.getShader(MapShaderId::Tiles).setUniform("u_wall_color", g_wall_color);
        s_shaders.getShader(MapShaderId::Tiles).setUniform("u_offset", Vec2{0.f, 0.f});
        // s_shaders.getShader(MapShaderId::Tiles).setUniform("u_id_offset", (uint32_t)(chunk_id * CHUNKS_CELL_COUNT));
        s_shaders.getShader(MapShaderId::Tiles).use();
        glDrawArraysInstanced(GL_TRIANGLES, 0, 6, map.tilesCount());
        // glCheckError();
        // }

        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, 0);
        glBindBufferBase(GL_UNIFORM_BUFFER, 3, 0);

        glPopDebugGroup();
    }
    void drawTiles(const Map &map,
                   Rectf bounds,
                   Renderer &canvas,
                   Assets &assets,
                   const glm::mat4 &view_proj,
                   const glm::mat4 &light_view)
    {

        s_shaders.getShader(MapShaderId::Tiles).setUniform("u_view_projection", view_proj);
        s_shaders.getShader(MapShaderId::Tiles).setUniform("u_light_view", light_view);
        canvas.getTarget().bind();

        glBindVertexArray(s_tile_vao);
        glBindBuffer(GL_ARRAY_BUFFER, s_tile_vbo);
        glBindBufferBase(GL_UNIFORM_BUFFER, 3, s_tileset_ubo);
        glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(g_tile_atlas), g_tile_atlas.data());
        //! tiles themselves
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, s_map_ssbo);
        // for (std::size_t chunk_id = 0; chunk_id < map.chunks.size(); ++chunk_id)
        // {
        //     if (!isVisible(chunk_id, view_proj))
        //     {
        //         continue;
        //     }

        glCheckError();
        glActiveTexture(GL_TEXTURE0 + 0);
        glBindTexture(GL_TEXTURE_2D, assets.atlases.getTexture(TextureId::TileSet).getHandle());
        s_shaders.getShader(MapShaderId::Tiles).setUniform("u_color_factor", 1.0f);
        s_shaders.getShader(MapShaderId::Tiles).setUniform("u_offset", Vec2{0.f, g_drop_shadow_offset});
        s_shaders.getShader(MapShaderId::Tiles).setUniform("u_wall_color", g_wall_color);
        // s_shaders.getShader(MapShaderId::Tiles).setUniform("u_id_offset", (uint32_t)(chunk_id * CHUNKS_CELL_COUNT));
        s_shaders.getShader(MapShaderId::Tiles).use();
        glDrawArraysInstanced(GL_TRIANGLES, 0, 6, map.tilesCount());
        glCheckError();
        // }
    }

    void drawTilesEditor(const Map &map,
                         Rectf bounds,
                         Renderer &canvas,
                         Assets &assets,
                         const glm::mat4 &view_proj)
    {

        s_shaders.getShader(MapShaderId::TilesEditor).setUniform("u_view_projection", view_proj);
        canvas.getTarget().bind();

        glBindVertexArray(s_tile_vao);
        glBindBuffer(GL_ARRAY_BUFFER, s_tile_vbo);
        glBindBufferBase(GL_UNIFORM_BUFFER, 3, s_tileset_ubo);
        glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(g_tile_atlas), g_tile_atlas.data());
        //! tiles themselves
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, s_map_ssbo);
        // for (std::size_t chunk_id = 0; chunk_id < map.chunks.size(); ++chunk_id)
        // {
        //     if (!isVisible(chunk_id, view_proj))
        //     {
        //         continue;
        //     }

        glCheckError();
        glActiveTexture(GL_TEXTURE0 + 0);
        glBindTexture(GL_TEXTURE_2D, assets.atlases.getTexture(TextureId::TileSet).getHandle());
        s_shaders.getShader(MapShaderId::TilesEditor).setUniform("u_color_factor", 1.0f);
        s_shaders.getShader(MapShaderId::TilesEditor).setUniform("u_offset", Vec2{0.f, g_drop_shadow_offset});
        s_shaders.getShader(MapShaderId::TilesEditor).setUniform("u_wall_color", g_wall_color);
        // s_shaders.getShader(MapShaderId::Tiles).setUniform("u_id_offset", (uint32_t)(chunk_id * CHUNKS_CELL_COUNT));
        s_shaders.getShader(MapShaderId::TilesEditor).use();
        glDrawArraysInstanced(GL_TRIANGLES, 0, 6, map.tilesCount());
        glCheckError();
        // }
    }

    void moveLightBuffer(Vec2i dr_tiles)
    {
        Vec2i light_buffer_size = s_light_buffer1->getSize();

        s_light_buffer2->clear({0, 0, 0, 0});
        glBlitNamedFramebuffer(
            s_light_buffer1->getTargetHandle(),
            s_light_buffer2->getTargetHandle(),
            std::max(0, dr_tiles.x),
            std::max(0, dr_tiles.y),
            std::min(light_buffer_size.x, light_buffer_size.x + dr_tiles.x),
            std::min(light_buffer_size.y, light_buffer_size.y + dr_tiles.y),
            std::max(0, -dr_tiles.x),
            std::max(0, -dr_tiles.y),
            std::min(light_buffer_size.x, light_buffer_size.x - dr_tiles.x),
            std::min(light_buffer_size.y, light_buffer_size.y - dr_tiles.y),
            GL_COLOR_BUFFER_BIT,
            GL_NEAREST);
        std::swap(s_light_buffer1, s_light_buffer2);
        glCheckError();
    }

    static ChunkCoord s_ll_lightgrid_chunk_coord = {0, 0};

    void renderLights(const Map &map,
                      Vec2 player_pos,
                      Renderer &canvas,
                      const glm::mat4 &view_proj,
                      Assets &assets)
    {
        PUSH_DEBUG_LITERAL_GL(0, "Lights Render");

        RenderTarget *p_window_target = &canvas.getTarget();
        View old_view = canvas.m_view;
        BlendParams old_blend = canvas.m_blend_factors;

        //! draw enivornment data into framebuffer
        glViewport(0,
                   0,
                   s_environment_buffer->getSize().x,
                   s_environment_buffer->getSize().y);

        s_shaders.getShader(MapShaderId::LightEnvironment).setUniform("u_buffer_size", (float)(CHUNK_SIZE * LIGHT_CHUNK_COUNT));

        PUSH_DEBUG_LITERAL_GL(0, "Lights Enviroment");
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, MAP_TILES_BUFFER_BINDING, s_map_ssbo);
        glBindVertexArray(s_tile_vao);
        glBindBuffer(GL_ARRAY_BUFFER, s_tile_vbo);
        glCheckError();

        s_environment_buffer->bind();
        for (ChunkId chunk_id : map.changed_chunk_ids)
        {
            const MapChunk &chunk = map.chunks.at(chunk_id);
            ChunkCoord coord = map.chunkCoord(chunk_id);

            s_shaders.getShader(MapShaderId::LightEnvironment).setUniform("u_chunk_coord", Vec2i{coord.x, coord.y});
            s_shaders.getShader(MapShaderId::LightEnvironment).setUniform("u_chunk_id", (int)chunk_id);
            s_shaders.getShader(MapShaderId::LightEnvironment).use();

            glDrawArraysInstanced(GL_TRIANGLES, 0, 6, chunk.tiles.size());
        }

        POP_DEBUG_GL();

        s_light_buffer1->bind();
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, 0);
        //! draw light sources

        BlendParams blend = {BlendFactor::SrcAlpha, BlendFactor::OneMinusSrcAlpha, BlendFactor::SrcAlpha, BlendFactor::OneMinusSrcAlpha};
        {
            TimingsBlock block{g_timings, "Simulate Lights"};
            PUSH_DEBUG_LITERAL_GL(0, "Lights Simulate");
            //! simulate light evolution
            auto &light_sim_shader = s_shaders.getShader(MapShaderId::LightSimulation);
            light_sim_shader.setUniform("u_diffusivity", s_light_properties.diffusivity);
            light_sim_shader.setUniform("u_absorptivity", s_light_properties.absorptivity);
            light_sim_shader.setUniform("u_cutoff", s_light_properties.cutoff);
            setBlendParams(blend);
            for (int i = 0; i < s_light_properties.simulation_iterations; ++i)
            {
                s_screen_sprite->draw(*s_light_buffer2, light_sim_shader, TextureArray{s_light_buffer1->getHandle(), s_environment_buffer->getHandle()});
                std::swap(s_light_buffer1, s_light_buffer2);
            }
            POP_DEBUG_GL();
        }

        PUSH_DEBUG_LITERAL_GL(0, "Lights Combine");
        //! multiply scene in window by light values
        View light_view = getLightBufferView(map);
        Vec2 camera_ll = old_view.getCenter() - old_view.getSize() / 2.f;
        camera_ll = light_view.transformToScreen(camera_ll, {1.f, 1.f});
        Vec2 camera_size = old_view.getSize();
        camera_size = Vec2{camera_size.x / light_view.getSize().x, camera_size.y / light_view.getSize().y};
        //! position of camera w.r.t. light_buffer coordinates
        s_shaders.getShader(MapShaderId::LightAdd).setUniform("u_camera_ll", camera_ll);
        s_shaders.getShader(MapShaderId::LightAdd).setUniform("u_camera_size", camera_size);
        s_shaders.getShader(MapShaderId::LightAdd).setUniform("u_light_hardness", s_light_properties.hardness);
        s_shaders.getShader(MapShaderId::LightAdd).setUniform("u_light_shininess", s_light_properties.shininess);
        blend = {BlendFactor::SrcAlpha, BlendFactor::SrcColor, BlendFactor::Zero, BlendFactor::Zero};
        setBlendParams(blend);
        s_screen_sprite->draw(*p_window_target, s_shaders.getShader(MapShaderId::LightAdd), s_light_buffer1->getTexture());
        POP_DEBUG_GL();

        canvas.m_blend_factors = old_blend;
        canvas.setTarget(*p_window_target);
        canvas.m_view = old_view;
        setBlendParams(old_blend);
        glCheckError();

        POP_DEBUG_GL();
    }

    void updateTileMapOnGpu(const Map &map)
    {
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, s_map_ssbo);
        glBufferData(GL_SHADER_STORAGE_BUFFER, sizeof(map), (void *)&map, GL_DYNAMIC_DRAW);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
    }

    static void initTileMap(Assets &assets)
    {

        struct TileData
        {
            utils::Vector2f pos;
            utils::Vector2f tex;
        };

        static TileData tile[6] = {
            {{-0.f, -0.f}, {0.f, 0.f}},
            {{+1.f, -0.f}, {1.f, 0.f}},
            {{-0.f, +1.f}, {0.f, 1.f}},

            {{-0.f, +1.f}, {0.f, 1.f}},
            {{+1.f, -0.f}, {1.f, 0.f}},
            {{+1.f, +1.f}, {1.f, 1.f}},
        };

        glGenBuffers(1, &s_tile_vbo);
        glGenBuffers(1, &s_map_ssbo);
        glGenVertexArrays(1, &s_tile_vao);

        //! create vaos
        glBindVertexArray(s_tile_vao);
        glBindBuffer(GL_ARRAY_BUFFER, s_tile_vbo);
        glBufferData(GL_ARRAY_BUFFER,
                     sizeof(tile),
                     tile,
                     GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(tile[0]), 0);
        glCheckError();
        glVertexAttribDivisor(0, 0);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(tile[0]), (void *)sizeof(tile[0].pos));
        glCheckError();
        glVertexAttribDivisor(1, 0);
        // glBindBuffer(GL_ARRAY_BUFFER, 0);

        //! create map ssbo
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, s_map_ssbo);
        glBufferData(GL_SHADER_STORAGE_BUFFER, sizeof(g_map), (void *)&g_map, GL_DYNAMIC_DRAW);
        glCheckError();

        // glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);

        glBindVertexArray(0);

        //! load texture coordinates into the UBO
        auto &atlas = assets.atlases.getAtlas(TextureId::TileSet);
        Vec2 atlas_size = assets.atlases.getTexture(TextureId::TileSet).getSize();
        assert(atlas.size() <= g_tile_atlas.size());
        for (auto &[id, tex_rect, sprite_name] : atlas)
        {
            std::size_t i = (std::size_t)stringToEnum<TileType>(sprite_name);
            g_tile_atlas[i] = {tex_rect.pos_x / atlas_size.x,
                               tex_rect.pos_y / atlas_size.y,
                               tex_rect.width / atlas_size.x,
                               tex_rect.height / atlas_size.y};
        }

        g_tile_atlas[(int)TileType::None] = Rectf{0, 0, 1, 1};
        glGenBuffers(1, &s_tileset_ubo);
        glBindBuffer(GL_UNIFORM_BUFFER, s_tileset_ubo);
        glBufferData(GL_UNIFORM_BUFFER, sizeof(g_tile_atlas), g_tile_atlas.data(), GL_STATIC_DRAW);
        glBindBuffer(GL_UNIFORM_BUFFER, 0);
        glCheckError();
    }

    void initLight(utils::Vector2u map_size)
    {
        utils::Vector2u light_buffer_size = map_size * (uint32_t)LIGHT_TILES_PER_CHUNK_TILE;
        // static int s_light_buffer_size = CHUNK_SIZE * CHUNKS_IN_MAP_COUNT;
        s_environment_buffer = std::make_unique<FrameBuffer>(light_buffer_size.x, light_buffer_size.y, TextureOptions{});

        TextureOptions light_options;
        light_options.wrap_x = TexWrapParam::ClampEdge;
        light_options.wrap_y = TexWrapParam::ClampEdge;
        light_options.internal_format = TextureFormat::RGBA16F;
        light_options.format = TextureFormat::RGBA;
        light_options.data_type = TextureDataTypes::HalfFloat;
        light_options.mag_param = TexMappingParam::Linear;
        light_options.min_param = TexMappingParam::Linear;
        light_options.mipmap_levels = 0;
        s_light_buffer1 = std::make_unique<FrameBuffer>(light_buffer_size.x, light_buffer_size.y, light_options);
        s_light_buffer2 = std::make_unique<FrameBuffer>(light_buffer_size.x, light_buffer_size.y, light_options);

        s_screen_sprite = std::make_unique<ScreenSprite>();

        s_light_buffer1->clear({0, 0, 0, 0});
        s_light_buffer2->clear({0, 0, 0, 0});
    }

    void loadShaders()
    {

        std::filesystem::path absolute_path = {std::string{RESOURCES_DIR} + "Shaders/map/"};

        std::array<std::vector<ShaderRepresentation>, (int)MapShaderId::Count> pipelines;
        pipelines[(int)MapShaderId::Tiles] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"tiles.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"tile.frag"}},
        };
        pipelines[(int)MapShaderId::TilesEditor] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"tiles.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"tileEditor.frag"}},
        };
        pipelines[(int)MapShaderId::Ground] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"ground.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"groundTile.frag"}},
        };
        pipelines[(int)MapShaderId::Quad] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"quad.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"quad.frag"}},
        };
        pipelines[(int)MapShaderId::TilesShadow] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"tilesShadow.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"tilesShadow.frag"}},
        };
        pipelines[(int)MapShaderId::LightAdd] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"lightMultiply.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"lightMultiply.frag"}},
        };
        pipelines[(int)MapShaderId::LightSimulation] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"lightSim.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"lightSim.frag"}},
        };
        pipelines[(int)MapShaderId::LightEnvironment] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"lightEnvironmentChunk.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"lightEnvironment.frag"}},
        };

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
            s_shaders.insertShader(enumToString((MapShaderId)(i)), pipeline);
            i++;
        }
    }

    void clearLight(Color color)
    {
        s_light_buffer1->clear(color);
    }

    ShaderProgram &getShader(MapShaderId id)
    {
        return s_shaders.getShader(id);
    }

    FrameBuffer &getLightBuffer()
    {
        return *s_light_buffer1;
    }

    View getLightBufferView(const Map &map)
    {
        Vec2 buffer_size = LIGHT_GRID_TILE_DIM * s_light_buffer1->getSize();
        ChunkCoord coord = {s_ll_lightgrid_chunk_coord.x, s_ll_lightgrid_chunk_coord.y};
        ChunkId chunk_id = coord.x + coord.y * CHUNKS_IN_MAP_COUNT;

        Vec2 light_buffer_offset = map.chunkLowerLeft(chunk_id); // lower left light buffer coordinate in world

        View view;
        view.setCenter(light_buffer_offset + buffer_size / 2.f);
        view.setSize(buffer_size);
        return view;
    }

    void recompileShaders()
    {
        s_shaders.refresh();
    }

} // namespace render