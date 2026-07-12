#include "MapRenderer.h"

#include <IncludesGl.h>
#include <Renderer.h>
#include <Shader.h>
#include <ViewMatrix.h>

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

    void init(Assets &assets)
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

            // for (int i = 0; i < chunk.tiles.size(); ++i)
            // {
            //     auto chunk_tile_ll = ChunkCoord(info.coords.x * CHUNK_SIZE, info.coords.y * CHUNK_SIZE);
            //     auto chunk_ll = Vec2(float(chunk_tile_ll.x) * TILE_DIM, float(chunk_tile_ll.y) * TILE_DIM);

            //     //! tile coord inside a chunk
            //     auto tile_coord_offset = TileCoord(i% CHUNK_SIZE, i/ CHUNK_SIZE);
            //     auto tile_coord = chunk_tile_ll + tile_coord_offset;
            //     auto tile_pos = Vec2(float(tile_coord.x) * TILE_DIM, float(tile_coord.y) * TILE_DIM);

            //     auto pos = Vec2{0.f, 1.f} * TILE_DIM+ tile_pos;
            //     glm::vec4 res = view_mat * glm::vec4(pos.x - WORLD_CENTER.x, pos.y - WORLD_CENTER.y, 0., 1.0);
            //     std::cout << res.x << " " << res.y << std::endl;
            // }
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

} // namespace render