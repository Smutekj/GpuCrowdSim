#include "MapRenderer.h"

#include <IncludesGl.h>
#include <Renderer.h>
#include <Shader.h>
#include <ViewMatrix.h>

#include "Assets.h"

namespace render
{

    struct TileAttributes
    {
        int id;
    };

    GLuint s_map_ssbo = 0;
    GLuint s_tile_vbo = 0;
    GLuint s_tile_vao = 0;

    Shader s_chunk_shader;

    struct TileAttributes
    {
    };

    void init()
    {
        std::filesystem::path vert_path = std::string{RESOURCES_DIR} + "Shaders/map/chunk.vert";
        std::filesystem::path frag_path = std::string{RESOURCES_DIR} + "Shaders/map/tile.frag";
        
        s_chunk_shader = Shader{vert_path, frag_path};

        struct TileData
        {
            utils::Vector2f pos;
            utils::Vector2f tex;
        };

        static TileData tile[6] = {
            {{-1.f, -1.f}, {0.f, 1.f}},
            {{+1.f, -1.f}, {0.f, 1.f}},
            {{-1.f, +1.f}, {0.f, 1.f}},

            {{-1.f, +1.f}, {0.f, 1.f}},
            {{+1.f, -1.f}, {0.f, 1.f}},
            {{+1.f, +1.f}, {0.f, 1.f}},
        };

        glGenBuffers(1, &s_tile_vbo);
        glGenBuffers(1, &s_map_ssbo);
        glGenVertexArrays(1, &s_tile_vao);

        //! create vaos
        glBindBuffer(GL_ARRAY_BUFFER, s_tile_vao);

        glBindVertexArray(s_tile_vao);
        glBufferData(GL_ARRAY_BUFFER,
                     sizeof(tile),
                     tile,
                     GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(tile[0].pos), 0);
        glCheckError();
        glVertexAttribDivisor(0, 0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(tile[0].tex), (void *)sizeof(tile[0].pos));
        glCheckError();
        glVertexAttribDivisor(1, 0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);

        //! create map ssbo
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, s_map_ssbo);
        glBufferData(GL_SHADER_STORAGE_BUFFER, sizeof(g_map), (void *)&g_map, GL_READ_ONLY);

        glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
    };

    void deinit()
    {
    }
    void renderMap2(Rectf bounds, Renderer &canvas, Assets &assets)
    {

        glm::mat4 view_mat = getMatrix(canvas.m_view);
        s_chunk_shader.setUniform("u_view_projection", view_mat);
        s_chunk_shader.setUniform("u_tile_size", TILE_DIM);
        s_chunk_shader.setUniform("u_chunk_size", CHUNK_SIZE);

        glBindBuffer(GL_SHADER_STORAGE_BUFFER, s_map_ssbo);
        glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(g_map.chunks), g_map.chunks.data());

        for (std::size_t chunk_id = 0; chunk_id < g_map.chunks.size(); ++chunk_id)
        {
            const MapChunk &chunk = g_map.chunks.at(chunk_id);
            const ChunkInfo &info = g_map.chunks_info.at(chunk_id);

            if (info.state != ChunkState::Loaded ||
                !info.intersetcts(bounds))
            {
                continue;
            }

            s_chunk_shader.setUniform("u_chunk_coord", info.coords);
            s_chunk_shader.use();

            glBindVertexArray(s_tile_vao);
            // glBindBuffer(GL_ARRAY_BUFFER, s_tile_vbo);
            // glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(chunk.tiles), chunk.tiles.data());

            glDrawArraysInstanced(GL_TRIANGLES, 0, 6, chunk.tiles.size());
            
            glBindBuffer(GL_ARRAY_BUFFER, 0);
            glBindVertexArray(0);
        }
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