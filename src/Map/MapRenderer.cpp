#include "MapRenderer.h"

#include <IncludesGl.h>
#include <Renderer.h>
#include <Shader.h>
#include <ViewMatrix.h>
#include <PostEffects.h>
#include <Rectangle.h>

#include "Assets.h"
#include "serializers.h"

namespace render
{
    GLuint s_map_ssbo = 0;
    GLuint s_tile_vbo = 0;
    GLuint s_tile_vao = 0;
    GLuint s_tileset_ubo = 0;

    std::array<Rectf, (int)TileType::Count> tile_atlas;

    std::unique_ptr<BloomPhysical> s_bloom_effect;

    //! light stuff
    LightProperties s_light_properties;
    inline constexpr static float LIGHT_GRID_MOVE_RADIUS = TILE_DIM * 5.f; //! distance from s_map_center, where the grid gets re-centered around the play
    inline static Vec2 s_light_buffer_world_center = {0.f};
    inline constexpr static int LIGHT_TILES_PER_CHUNK_TILE = 2;
    inline constexpr static float LIGHT_GRID_TILE_DIM = TILE_DIM / LIGHT_TILES_PER_CHUNK_TILE;
    inline constexpr static ChunkId LIGHT_CHUNK_COUNT = 3;
    inline constexpr static ChunkId LIGHT_GRID_SIZE = LIGHT_TILES_PER_CHUNK_TILE * CHUNK_SIZE * LIGHT_CHUNK_COUNT;

    std::unique_ptr<FrameBuffer> s_environment_buffer; //! contains info about pixels light permitivity
    std::unique_ptr<FrameBuffer> s_light_buffer1;
    std::unique_ptr<FrameBuffer> s_light_buffer2;

    std::unique_ptr<ScreenSprite> s_screen_sprite;

    ShaderProgramHolder s_shaders;

    LightProperties::LightProperties()
        : absorptivity(50000.f),
          diffusivity(0.20f),
          ambient_light(Color{0., 0., 0., 0.1}),
          cutoff(0.0f),
          hardness(0.6f),
          simulation_iterations(10),
          shininess(0.1)
    {
    }

    static void initTileMap(Assets &assets, int width, int height);
    static void initLight(Assets &assets, int width, int height);
    static void loadShaders();

    void init(Assets &assets, int width, int height)
    {
        loadShaders();

        initTileMap(assets, width, height);

        initLight(assets, width, height);
    }

    void deinit()
    {
    }

    void renderMap(Rectf bounds,
                   Renderer &canvas,
                   Renderer &shiny_canvas,
                   Assets &assets)
    {
        glm::mat4 view_mat = getMatrix(canvas.m_view);
        ShaderProgram &chunk_shader = s_shaders.getShader(MapShaderId::Tiles);
        chunk_shader.setUniform("u_view_projection", view_mat);
        chunk_shader.setUniform("u_tile_dim", (float)TILE_DIM);
        chunk_shader.setUniform("u_chunk_size", (int)CHUNK_SIZE);
        chunk_shader.setUniform("u_chunks_in_map_count", (int)CHUNKS_IN_MAP_COUNT);
        chunk_shader.setUniform("u_lower_left_chunk_coord", utils::Vector2i{g_map.lower_left_coord});
        chunk_shader.setUniform("u_origin", Vec2{WORLD_CENTER});

        canvas.getTarget().bind();
        BlendParams blend = {BlendFactor::One, BlendFactor::OneMinusSrcAlpha, BlendFactor::One, BlendFactor::OneMinusSrcAlpha};
        setBlendParams(blend);

        // glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(g_map.chunks), g_map.chunks.data());
        //! update tile_ssbo but only for changed chunks
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, s_map_ssbo);
        for (std::size_t chunk_id : g_map.changed_chunk_ids)
        {
            std::size_t chunk_byte_size = sizeof(g_map.chunks[chunk_id]);
            glBufferSubData(GL_SHADER_STORAGE_BUFFER, chunk_byte_size * chunk_id, chunk_byte_size, g_map.chunks[chunk_id].tiles.data());
            glCheckError();
        }
        glBindVertexArray(s_tile_vao);
        glBindBuffer(GL_ARRAY_BUFFER, s_tile_vbo);
        glBindBufferBase(GL_UNIFORM_BUFFER, 3, s_tileset_ubo);
        glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(tile_atlas), tile_atlas.data());

        for (std::size_t chunk_id = 0; chunk_id < g_map.chunks.size(); ++chunk_id)
        {
            const MapChunk &chunk = g_map.chunks.at(chunk_id);
            const ChunkInfo &info = g_map.chunks_info.at(chunk_id);

            if (info.state != ChunkState::Loaded ||
                !info.intersetcts(bounds))
            {
                continue;
            }

            chunk_shader.setUniform("u_chunk_coord", utils::Vector2i{info.coords});
            chunk_shader.use();

            glActiveTexture(GL_TEXTURE0 + 0);
            glBindTexture(GL_TEXTURE_2D, assets.atlases.getTexture(TextureId::TileSet).getHandle());
            glCheckError();

            // glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(chunk.tiles), chunk.tiles.data());

            glDrawArraysInstanced(GL_TRIANGLES, 0, 6, chunk.tiles.size());
            glCheckError();
        }

        shiny_canvas.getTarget().bind();
        ShaderProgram &shiny_chunk_shader = s_shaders.getShader(MapShaderId::TilesShiny);
        shiny_chunk_shader.setUniform("u_view_projection", view_mat);
        shiny_chunk_shader.setUniform("u_tile_dim", (float)TILE_DIM);
        shiny_chunk_shader.setUniform("u_chunk_size", (int)CHUNK_SIZE);
        shiny_chunk_shader.setUniform("u_chunks_in_map_count", (int)CHUNKS_IN_MAP_COUNT);
        shiny_chunk_shader.setUniform("u_lower_left_chunk_coord", utils::Vector2i{g_map.lower_left_coord});
        shiny_chunk_shader.setUniform("u_origin", Vec2{WORLD_CENTER});
        glActiveTexture(GL_TEXTURE0 + 0);
        glBindTexture(GL_TEXTURE_2D, assets.atlases.getTexture(TextureId::TileSet).getHandle());
        glCheckError();
        for (std::size_t chunk_id = 0; chunk_id < g_map.chunks.size(); ++chunk_id)
        {
            const MapChunk &chunk = g_map.chunks.at(chunk_id);
            const ChunkInfo &info = g_map.chunks_info.at(chunk_id);

            if (info.state != ChunkState::Loaded || !info.intersetcts(bounds))
            {
                continue;
            }

            shiny_chunk_shader.setUniform("u_chunk_coord", utils::Vector2i{info.coords});
            glCheckError();
            shiny_chunk_shader.use();

            glDrawArraysInstanced(GL_TRIANGLES, 0, 6, chunk.tiles.size());
            glCheckError();
        }
        s_bloom_effect->process(static_cast<FrameBuffer &>(shiny_canvas.getTarget()).getTexture(), canvas);
        glCheckError();

        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, 0);
        glBindBufferBase(GL_UNIFORM_BUFFER, 3, 0);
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
        glCheckError();
        std::swap(s_light_buffer1, s_light_buffer2);
    }

    static ChunkCoord s_ll_lightgrid_chunk_coord;

    void renderLights(Vec2 player_pos,
                      Renderer &canvas,
                      Assets &assets
                      )
    {

        auto *p_window_target = &canvas.getTarget();
        auto old_view = canvas.m_view;

        //! draw enivornment data into framebuffer
        s_environment_buffer->clear({0, 0, 0, 0});
        s_environment_buffer->bind();
        glViewport(0,
                   0,
                   s_environment_buffer->getSize().x,
                   s_environment_buffer->getSize().y);

        s_shaders.getShader(MapShaderId::LightEnvironment).setUniform("u_chunk_size", (int)CHUNK_SIZE);
        s_shaders.getShader(MapShaderId::LightEnvironment).setUniform("u_buffer_size", (float)(CHUNK_SIZE * LIGHT_CHUNK_COUNT));

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, s_map_ssbo);
        glBindVertexArray(s_tile_vao);
        glBindBuffer(GL_ARRAY_BUFFER, s_tile_vbo);
        glCheckError();
        ChunkCoord ll_chunk_coord = chunkCoordAt(player_pos - Vec2{CHUNK_DIM} * (LIGHT_CHUNK_COUNT / 2));
        if (s_ll_lightgrid_chunk_coord != ll_chunk_coord)
        {
            Vec2i dr = Vec2i{ll_chunk_coord} - Vec2i{s_ll_lightgrid_chunk_coord};
            moveLightBuffer(dr * CHUNK_SIZE * LIGHT_TILES_PER_CHUNK_TILE);
            s_light_buffer_world_center = {std::floor(player_pos.x / TILE_DIM) * TILE_DIM,
                                           std::floor(player_pos.y / TILE_DIM) * TILE_DIM};
            s_ll_lightgrid_chunk_coord = ll_chunk_coord;
        }
        //! draw light environment data for each chunk covering the light buffer
        for (std::size_t diy = 0; diy < LIGHT_CHUNK_COUNT; ++diy)
        {
            for (std::size_t dix = 0; dix < LIGHT_CHUNK_COUNT; ++dix)
            {
                ChunkCoord coord = {s_ll_lightgrid_chunk_coord.x - g_map.lower_left_coord.x + dix,
                                    s_ll_lightgrid_chunk_coord.y - g_map.lower_left_coord.y + diy};
                ChunkId chunk_id = coord.x + coord.y * CHUNKS_IN_MAP_COUNT;
                const MapChunk &chunk = g_map.chunks.at(chunk_id);
                const ChunkInfo &info = g_map.chunks_info.at(chunk_id);

                s_shaders.getShader(MapShaderId::LightEnvironment).setUniform("u_chunk_coord", Vec2i{dix, diy});
                s_shaders.getShader(MapShaderId::LightEnvironment).setUniform("u_chunk_id", (int)chunk_id);
                s_shaders.getShader(MapShaderId::LightEnvironment).use();

                glDrawArraysInstanced(GL_TRIANGLES, 0, 6, chunk.tiles.size());
            }
        }

        s_light_buffer1->bind();
        s_shaders.getShader(MapShaderId::LightEnvironmentShiny).setUniform("u_chunk_size", (int)CHUNK_SIZE);
        s_shaders.getShader(MapShaderId::LightEnvironmentShiny).setUniform("u_buffer_size", (float)(CHUNK_SIZE * LIGHT_CHUNK_COUNT));
        //! make siny tiles emit light
        /* for (std::size_t diy = 0; diy < LIGHT_CHUNK_COUNT; ++diy)
        {
            for (std::size_t dix = 0; dix < LIGHT_CHUNK_COUNT; ++dix)
            {
                ChunkCoord coord = {s_ll_lightgrid_chunk_coord.x - g_map.lower_left_coord.x + dix,
                                    s_ll_lightgrid_chunk_coord.y - g_map.lower_left_coord.y + diy};
                ChunkId chunk_id = coord.x + coord.y * CHUNKS_IN_MAP_COUNT;
                const MapChunk &chunk = g_map.chunks.at(chunk_id);
                const ChunkInfo &info = g_map.chunks_info.at(chunk_id);

                s_shaders.getShader(MapShaderId::LightEnvironmentShiny).setUniform("u_chunk_coord", Vec2i{dix, diy});
                s_shaders.getShader(MapShaderId::LightEnvironmentShiny).setUniform("u_chunk_id", (int)chunk_id);
                s_shaders.getShader(MapShaderId::LightEnvironmentShiny).use();

                glDrawArraysInstanced(GL_TRIANGLES, 0, 6, chunk.tiles.size());
            }
        } */
        // glDrawArraysInstanced(GL_TRIANGLES, 0, 6, g_map.chunks.size() * g_map.chunks.front().tiles.size());
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, 0);

        //! draw light sources
        BlendParams old_blend = canvas.m_blend_factors;
        canvas.setTarget(*s_light_buffer1);
        s_light_buffer1->bind();
        canvas.m_view = canvas.getDefaultView();
        BlendParams blend = {BlendFactor::SrcAlpha, BlendFactor::OneMinusSrcAlpha, BlendFactor::SrcAlpha, BlendFactor::OneMinusSrcAlpha};
        canvas.m_blend_factors = blend;
        setBlendParams(blend);
        Vec2 buffer_size = s_light_buffer1->getSize();
        ChunkCoord coord = {s_ll_lightgrid_chunk_coord.x - g_map.lower_left_coord.x,
                            s_ll_lightgrid_chunk_coord.y - g_map.lower_left_coord.y};
        ChunkId chunk_id = coord.x + coord.y * CHUNKS_IN_MAP_COUNT;
        Vec2 light_buffer_offset = g_map.chunks_info.at(chunk_id).lowerLeft(); // lower left light buffer coordinate in world
        // for (const auto &light : lights)
        // {
        //     // canvas.drawCricleBatched((light.pos - light_buffer_offset) / LIGHT_GRID_TILE_DIM, light.radius / LIGHT_GRID_TILE_DIM, light.color);
        //     // canvas.drawCricleBatched(light.pos, light.radius, light.color);
        // }
        // canvas.m_view = getLightBufferView();
        // canvas.drawAll();

        //! simulate light evolution
        auto &light_sim_shader = s_shaders.getShader(MapShaderId::LightSimulation);
        light_sim_shader.setUniform("u_diffusivity", s_light_properties.diffusivity);
        light_sim_shader.setUniform("u_absorptivity", s_light_properties.absorptivity);
        light_sim_shader.setUniform("u_cutoff", s_light_properties.cutoff);
        for (int i = 0; i < s_light_properties.simulation_iterations; ++i)
        {
            s_screen_sprite->draw(*s_light_buffer2, light_sim_shader, TextureArray{s_light_buffer1->getHandle(), s_environment_buffer->getHandle()});
            std::swap(s_light_buffer1, s_light_buffer2);
        }

        //! multiply scene in window by light values
        blend = {BlendFactor::SrcAlpha, BlendFactor::SrcColor, BlendFactor::Zero, BlendFactor::Zero};
        setBlendParams(blend);
        glCheckError();
        //! position of camera w.r.t. light_buffer coordinates
        Vec2 camera_ll = old_view.getCenter() - old_view.getSize() / 2.f;
        Vec2 camera_size = old_view.getSize();
        camera_ll = (camera_ll - light_buffer_offset) / LIGHT_GRID_TILE_DIM;
        camera_ll = Vec2{camera_ll.x / buffer_size.x, camera_ll.y / buffer_size.y};
        camera_size = Vec2{camera_size.x / LIGHT_GRID_TILE_DIM / buffer_size.x, camera_size.y / LIGHT_GRID_TILE_DIM / buffer_size.y};

        s_shaders.getShader(MapShaderId::LightAdd).setUniform("u_camera_ll", camera_ll);
        s_shaders.getShader(MapShaderId::LightAdd).setUniform("u_camera_size", camera_size);
        s_shaders.getShader(MapShaderId::LightAdd).setUniform("u_light_hardness", s_light_properties.hardness);
        s_shaders.getShader(MapShaderId::LightAdd).setUniform("u_light_shininess", s_light_properties.shininess);
        s_screen_sprite->draw(*p_window_target, s_shaders.getShader(MapShaderId::LightAdd), s_light_buffer1->getTexture());

        canvas.m_blend_factors = old_blend;
        canvas.setTarget(*p_window_target);
        canvas.m_view = old_view;
        setBlendParams(old_blend);
        glCheckError();
        // for (std::size_t diy = 0; diy < LIGHT_CHUNK_COUNT; ++diy)
        // {
        //     for (std::size_t dix = 0; dix < LIGHT_CHUNK_COUNT; ++dix)
        //     {
        //         ChunkCoord coord = {s_ll_lightgrid_chunk_coord.x - g_map.lower_left_coord.x + dix,
        //                             s_ll_lightgrid_chunk_coord.y - g_map.lower_left_coord.y + diy};
        //         ChunkId chunk_id = coord.x + coord.y * CHUNKS_IN_MAP_COUNT;
        //         const MapChunk &chunk = g_map.chunks.at(chunk_id);
        //         const ChunkInfo &info = g_map.chunks_info.at(chunk_id);

        //         BlurredRect r;
        //         r.pos = info.lowerLeft() + Vec2{CHUNK_DIM / 2.f};
        //         r.scale = Vec2{CHUNK_DIM / 2.f};
        //         r.corner_radius = 0.f;
        //         r.fill_color = {0, 0, 0, 0.0};
        //         r.outline_color = {0, 1, 0, 1};
        //         r.outline_width = TILE_DIM / 4.f;
        //         canvas.drawBatched(r, TextureArray{});
        //     }
        // }
        // canvas.drawAll();
    }

    void updateTileMapOnGpu()
    {
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, s_map_ssbo);
        glBufferData(GL_SHADER_STORAGE_BUFFER, sizeof(g_map), (void *)&g_map, GL_DYNAMIC_DRAW);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
    }

    static void initTileMap(Assets &assets, int width, int height)
    {
        TextureOptions bloom_options;
        bloom_options.wrap_x = TexWrapParam::ClampEdge;
        bloom_options.wrap_y = TexWrapParam::ClampEdge;
        bloom_options.internal_format = TextureFormat::R11G11B10F;
        bloom_options.format = TextureFormat::RGB;
        bloom_options.data_type = TextureDataTypes::HalfFloat;
        bloom_options.mag_param = TexMappingParam::Linear;
        bloom_options.min_param = TexMappingParam::Linear;
        s_bloom_effect = std::make_unique<BloomPhysical>(width, height, bloom_options);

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
        assert(atlas.size() <= tile_atlas.size());
        for (auto &[id, tex_rect, sprite_name] : atlas)
        {
            std::size_t i = (std::size_t)stringToEnum<TileType>(sprite_name);
            tile_atlas[i] = {tex_rect.pos_x / atlas_size.x,
                             tex_rect.pos_y / atlas_size.y,
                             tex_rect.width / atlas_size.x,
                             tex_rect.height / atlas_size.y};
        }

        tile_atlas[(int)TileType::None] = Rectf{0, 0, 1, 1};
        glGenBuffers(1, &s_tileset_ubo);
        glBindBuffer(GL_UNIFORM_BUFFER, s_tileset_ubo);
        glBufferData(GL_UNIFORM_BUFFER, sizeof(tile_atlas), tile_atlas.data(), GL_STATIC_DRAW);
        glBindBuffer(GL_UNIFORM_BUFFER, 0);
        glCheckError();
    }

    void initLight(Assets &assets, int width, int height)
    {
        // static int s_light_buffer_size = CHUNK_SIZE * CHUNKS_IN_MAP_COUNT;
        s_environment_buffer = std::make_unique<FrameBuffer>(LIGHT_GRID_SIZE, LIGHT_GRID_SIZE, TextureOptions{});

        TextureOptions light_options;
        light_options.wrap_x = TexWrapParam::ClampEdge;
        light_options.wrap_y = TexWrapParam::ClampEdge;
        light_options.internal_format = TextureFormat::RGBA16F;
        light_options.format = TextureFormat::RGBA;
        light_options.data_type = TextureDataTypes::HalfFloat;
        light_options.mag_param = TexMappingParam::Linear;
        light_options.min_param = TexMappingParam::Linear;
        light_options.mipmap_levels = 0;
        s_light_buffer1 = std::make_unique<FrameBuffer>(LIGHT_GRID_SIZE, LIGHT_GRID_SIZE, light_options);
        s_light_buffer2 = std::make_unique<FrameBuffer>(LIGHT_GRID_SIZE, LIGHT_GRID_SIZE, light_options);

        s_screen_sprite = std::make_unique<ScreenSprite>();

        s_light_buffer1->clear({0, 0, 0, 0});
        s_light_buffer2->clear({0, 0, 0, 0});
    }

    void loadShaders()
    {

        std::filesystem::path absolute_path = {std::string{RESOURCES_DIR} + "Shaders/map/"};

        std::array<std::vector<ShaderRepresentation>, (int)MapShaderId::Count> pipelines;
        pipelines[(int)MapShaderId::Tiles] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"chunk.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"tile.frag"}},
        };
        pipelines[(int)MapShaderId::TilesShiny] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"chunk.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"shinyTile.frag"}},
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
        pipelines[(int)MapShaderId::LightEnvironmentShiny] = {
            {ShaderType::Vertex, absolute_path / std::filesystem::path{"lightEnvironmentChunk.vert"}},
            {ShaderType::Fragment, absolute_path / std::filesystem::path{"lightEnvironmentShiny.frag"}},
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
   
    View getLightBufferView()
    {
        Vec2 buffer_size = LIGHT_GRID_TILE_DIM * s_light_buffer1->getSize();
        ChunkCoord coord = {s_ll_lightgrid_chunk_coord.x - g_map.lower_left_coord.x,
                            s_ll_lightgrid_chunk_coord.y - g_map.lower_left_coord.y};
        ChunkId chunk_id = coord.x + coord.y * CHUNKS_IN_MAP_COUNT;
        if(chunk_id >= g_map.chunks_info.size())
        {
            return {};
        }
        Vec2 light_buffer_offset = g_map.chunks_info.at(chunk_id).lowerLeft(); // lower left light buffer coordinate in world
    
        View view;
        view.setCenter(light_buffer_offset + buffer_size/2.f);
        view.setSize(buffer_size);
        return view;
    }

} // namespace render