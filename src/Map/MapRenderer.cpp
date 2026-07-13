#include "MapRenderer.h"

#include <IncludesGl.h>
#include <Renderer.h>
#include <Shader.h>
#include <ViewMatrix.h>
#include <Rectangle.h>

#include "Assets.h"
#include "serializers.h"

namespace render
{
    GLuint s_map_ssbo = 0;
    GLuint s_tile_vbo = 0;
    GLuint s_tile_vao = 0;
    GLuint s_tileset_ubo = 0;

    std::unique_ptr<Shader> s_chunk_shader;
    std::array<Rectf, (int)TileType::Count> tile_atlas;

    std::unique_ptr<Shader> s_tile_light_shader;
    std::unique_ptr<Shader> s_light_simulation_shader;
    std::unique_ptr<Shader> s_light_add_shader;
    std::unique_ptr<FrameBuffer> s_environment_buffer; //! contains info about pixels light permitivity
    std::unique_ptr<FrameBuffer> s_light_buffer1;      //! contains info about pixels light permitivity
    std::unique_ptr<FrameBuffer> s_light_buffer2;      //! contains info about pixels light permitivity

    std::unique_ptr<ScreenSprite> s_screen_sprite;

    static void initTileMap(Assets &assets);

    void init(Assets &assets)
    {
        initTileMap(assets);

        std::filesystem::path vert_sim_light_path = std::string{RESOURCES_DIR} + "Shaders/map/lightSim.vert";
        std::filesystem::path frag_sim_light_path = std::string{RESOURCES_DIR} + "Shaders/map/lightSim.frag";
        std::filesystem::path vert_light_path = std::string{RESOURCES_DIR} + "Shaders/map/chunkLight.vert";
        std::filesystem::path frag_light_path = std::string{RESOURCES_DIR} + "Shaders/map/chunkLight.frag";
        std::filesystem::path vert_light_add_path = std::string{RESOURCES_DIR} + "Shaders/map/lightMultiply.vert";
        std::filesystem::path frag_light_add_path = std::string{RESOURCES_DIR} + "Shaders/map/lightMultiply.frag";

        s_tile_light_shader = std::make_unique<Shader>(vert_light_path, frag_light_path);
        s_light_simulation_shader = std::make_unique<Shader>(vert_sim_light_path, frag_sim_light_path);
        s_light_add_shader = std::make_unique<Shader>(vert_light_add_path, frag_light_add_path);

        static int s_light_buffer_size = CHUNK_SIZE * CHUNKS_IN_MAP_COUNT;
        s_environment_buffer = std::make_unique<FrameBuffer>(s_light_buffer_size, s_light_buffer_size, TextureOptions{});

        TextureOptions light_options;
        light_options.wrap_x = TexWrapParam::ClampEdge;
        light_options.wrap_y = TexWrapParam::ClampEdge;
        light_options.internal_format = TextureFormat::RGBA16F;
        light_options.format = TextureFormat::RGBA;
        light_options.data_type = TextureDataTypes::HalfFloat;
        light_options.mag_param = TexMappingParam::Linear;
        light_options.min_param = TexMappingParam::Linear;
        light_options.mipmap_levels = 0;
        s_light_buffer1 = std::make_unique<FrameBuffer>(s_light_buffer_size, s_light_buffer_size, light_options);
        s_light_buffer2 = std::make_unique<FrameBuffer>(s_light_buffer_size, s_light_buffer_size, light_options);

        s_screen_sprite = std::make_unique<ScreenSprite>();

        s_light_buffer1->clear({0, 0, 0, 0});
        s_light_buffer2->clear({0, 0, 0, 0});
    }

    void deinit()
    {
    }

    void renderMap2(Rectf bounds, Renderer &canvas, Assets &assets)
    {

        glm::mat4 view_mat = getMatrix(canvas.m_view);
        s_chunk_shader->setUniform("u_view_projection", view_mat);
        s_chunk_shader->setUniform("u_tile_dim", (float)TILE_DIM);
        s_chunk_shader->setUniform("u_chunk_size", (int)CHUNK_SIZE);
        s_chunk_shader->setUniform("u_chunks_in_map_count", (int)CHUNKS_IN_MAP_COUNT);
        s_chunk_shader->setUniform("u_lower_left_chunk_coord", utils::Vector2i{g_map.lower_left_coord});
        s_chunk_shader->setUniform("u_origin", Vec2{WORLD_CENTER});

        canvas.getTarget().bind();

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, s_map_ssbo);
        glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(g_map.chunks), g_map.chunks.data());
        glBindVertexArray(s_tile_vao);
        glBindBuffer(GL_ARRAY_BUFFER, s_tile_vbo);
        glBindBufferBase(GL_UNIFORM_BUFFER, 3, s_tileset_ubo);
        glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(tile_atlas), tile_atlas.data());
        glCheckError();

        for (std::size_t chunk_id = 0; chunk_id < g_map.chunks.size(); ++chunk_id)
        {
            const MapChunk &chunk = g_map.chunks.at(chunk_id);
            const ChunkInfo &info = g_map.chunks_info.at(chunk_id);

            if (info.state != ChunkState::Loaded ||
                !info.intersetcts(bounds))
            {
                continue;
            }

            s_chunk_shader->setUniform("u_chunk_coord", utils::Vector2i{info.coords});
            s_chunk_shader->use();

            glActiveTexture(GL_TEXTURE0 + 0);
            glBindTexture(GL_TEXTURE_2D, assets.atlases.getAtlas("Tiles").getTexture().getHandle());
            glCheckError();

            // glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(chunk.tiles), chunk.tiles.data());

            glDrawArraysInstanced(GL_TRIANGLES, 0, 6, chunk.tiles.size());
            glCheckError();
        }
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, 0);
        glBindBufferBase(GL_UNIFORM_BUFFER, 3, 0);

        canvas.drawAll();
    }

    void renderLights(Rectf bounds,
                      Renderer &canvas,
                      Assets &assets,
                      const std::vector<LightSource> &lights)
    {
        auto *old_target = &canvas.getTarget();
        auto old_view = canvas.m_view;

        s_environment_buffer->bind();
        // s_environment_buffer->clear({0, 0, 0, 0});
        glViewport(0,
                   0,
                   s_environment_buffer->getSize().x,
                   s_environment_buffer->getSize().y);

        s_tile_light_shader->setUniform("u_chunk_size", (int)CHUNK_SIZE);
        s_tile_light_shader->setUniform("u_chunks_in_map_count", (int)CHUNKS_IN_MAP_COUNT);
        s_tile_light_shader->use();

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, s_map_ssbo);
        glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(g_map.chunks), g_map.chunks.data());
        glBindVertexArray(s_tile_vao);
        glBindBuffer(GL_ARRAY_BUFFER, s_tile_vbo);
        glCheckError();

        glDrawArraysInstanced(GL_TRIANGLES, 0, 6, g_map.chunks.size() * g_map.chunks.front().tiles.size());
        // for (std::size_t chunk_id = 0; chunk_id < g_map.chunks.size(); ++chunk_id)
        // {
        //     const MapChunk &chunk = g_map.chunks.at(chunk_id);
        //     const ChunkInfo &info = g_map.chunks_info.at(chunk_id);

        //     if (info.state != ChunkState::Loaded ||
        //         !info.intersetcts(bounds))
        //     {
        //         continue;
        //     }

        //     // glActiveTexture(GL_TEXTURE0 + 0);
        //     // glBindTexture(GL_TEXTURE_2D, assets.atlases.getAtlas("Tiles").getTexture().getHandle());
        //     // glCheckError();

        //     // glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(chunk.tiles), chunk.tiles.data());

        //     glCheckError();
        // }
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 2, 0);

        static bool drawn = false;

        canvas.setTarget(*s_light_buffer1);
        canvas.m_view = canvas.getDefaultView();
        BlendParams blend = {BlendFactor::SrcAlpha, BlendFactor::OneMinusSrcAlpha, BlendFactor::SrcAlpha, BlendFactor::OneMinusSrcAlpha};
        BlendParams old_blend = canvas.m_blend_factors;
        canvas.m_blend_factors = blend;
        setBlendParams(blend);
        Vec2 buffer_size = s_light_buffer1->getSize();
        Vec2 buffer_offset = g_map.chunks_info.at(0).lowerLeft();
        // if (!drawn)
        {
            for (const auto &light : lights)
            {
                canvas.drawCricleBatched((light.pos - buffer_offset) / TILE_DIM, light.radius / TILE_DIM, light.color);
            }
            canvas.drawAll();
            drawn = true;
        }
        // writeTextureToFile("../", "lights-before.png", *s_light_buffer1);

        setBlendParams(blend);
        //! simulate light evolution
        for (int i = 0; i < 2; ++i)
        {
            s_screen_sprite->draw(*s_light_buffer2, *s_light_simulation_shader, s_light_buffer1->getTexture(), s_environment_buffer->getTexture());
            // writeTextureToFile("../", "lights-after2.png", *s_light_buffer2);
            s_screen_sprite->draw(*s_light_buffer1, *s_light_simulation_shader, s_light_buffer2->getTexture(), s_environment_buffer->getTexture());
            // writeTextureToFile("../", "lights-after1.png", *s_light_buffer1);
        }

        //! multiply scene in window by light
        blend = {BlendFactor::Zero, BlendFactor::SrcColor, BlendFactor::Zero, BlendFactor::Zero};
        setBlendParams(blend);
        glCheckError();
        Vec2 camera_ll = old_view.getCenter() - old_view.getSize() / 2.f;
        Vec2 camera_size = old_view.getSize();
        camera_ll = (camera_ll - buffer_offset) / TILE_DIM;
        camera_ll = Vec2{camera_ll.x / buffer_size.x, camera_ll.y / buffer_size.y};
        camera_size = Vec2{camera_size.x / TILE_DIM / buffer_size.x, camera_size.y / TILE_DIM / buffer_size.y};

        s_light_add_shader->setUniform("u_camera_ll", camera_ll);
        s_light_add_shader->setUniform("u_camera_size", camera_size);
        s_screen_sprite->draw(*old_target, *s_light_add_shader, s_light_buffer1->getTexture());

        canvas.m_blend_factors = old_blend;
        canvas.setTarget(*old_target);
        canvas.m_view = old_view;
        glCheckError();
    }

    void renderMap(const Map &map, Rectf bounds, Renderer &canvas, Assets &assets)
    {
        std::vector<Vertex> tri(3);
        for (auto &v : tri)
        {
            v.color = {1, 1, 1, 1};
        }

        for (std::size_t chunk_id = 0; chunk_id < g_map.chunks.size(); ++chunk_id)
        {
            const MapChunk &chunk = map.chunks.at(chunk_id);
            const ChunkInfo &info = map.chunks_info.at(chunk_id);

            if (info.state != ChunkState::Loaded ||
                !info.intersetcts(bounds))
            {
                continue;
            }

            utils::Vector2f ll = info.lowerLeft();
            Sprite tile_sprite = assets.atlases.getSprite("Meteor");
            tile_sprite.setScale(TILE_DIM / 2.f, TILE_DIM / 2.f);
            for (int iy = 0; iy < CHUNK_SIZE; ++iy)
            {
                for (int ix = 0; ix < CHUNK_SIZE; ++ix)
                {
                    auto ll_tile = ll + TILE_DIM * Vec2{ix, iy};
                    const Tile &tile = chunk.tiles[ix + iy * CHUNK_SIZE];
                    tile_sprite.setPosition(ll + Vec2{(ix + 0.5f) * TILE_DIM, (iy + 0.5f) * TILE_DIM});
                    tile_sprite.m_color.a = tile.type == TileType::Rock ? 255 : 0;
                    // tile_sprite.m_tex_rect = {ll_tile.x, ll_tile.y, TILE_DIM, TILE_DIM};
                    if (tile.dir == TileDir::UpRight && tile.type == TileType::Rock)
                    {
                        tri[0].pos = ll + Vec2{(ix)*TILE_DIM, (iy)*TILE_DIM};
                        tri[1].pos = ll + Vec2{(ix + 1) * TILE_DIM, (iy)*TILE_DIM};
                        tri[2].pos = ll + Vec2{(ix)*TILE_DIM, (iy + 1) * TILE_DIM};
                        tri[0].tex_coord = tri[0].pos;
                        tri[1].tex_coord = tri[1].pos;
                        tri[2].tex_coord = tri[2].pos;
                        canvas.drawVertices(tri, canvas.getShader("Meteor"), tile_sprite.m_texture_handles);
                    }
                    else
                    {
                        canvas.drawSprite(tile_sprite);
                    }
                }
            }
        }
    }
    static void initTileMap(Assets &assets)
    {
        std::filesystem::path vert_path = std::string{RESOURCES_DIR} + "Shaders/map/chunk.vert";
        std::filesystem::path frag_path = std::string{RESOURCES_DIR} + "Shaders/map/tile.frag";
        s_chunk_shader = std::make_unique<Shader>(vert_path, frag_path);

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
        auto &atlas = assets.atlases.getAtlas("Tiles").getIds();
        Vec2 atlas_size = assets.atlases.getAtlas("Tiles").getTexture().getSize();
        assert(atlas.size() <= tile_atlas.size());
        for (auto &[id, tex_rect] : atlas)
        {
            tile_atlas[(int)stringToEnum(id, TileType::Count)] = Rectf{tex_rect.pos_x / atlas_size.x,
                                                                       tex_rect.pos_y / atlas_size.y,
                                                                       tex_rect.width / atlas_size.x,
                                                                       tex_rect.height / atlas_size.y};
        }
        tile_atlas[(int)TileType::None] = Rectf{0, 0, 1, 1};
        glGenBuffers(1, &s_tileset_ubo);
        glBindBuffer(GL_UNIFORM_BUFFER, s_tileset_ubo);
        glBufferData(GL_UNIFORM_BUFFER, sizeof(tile_atlas), tile_atlas.data(), GL_STATIC_DRAW); // allocate 152 bytes of memory
        glBindBuffer(GL_UNIFORM_BUFFER, 0);
        glCheckError();
    }

} // namespace render