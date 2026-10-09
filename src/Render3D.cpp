#include "Render3D.h"

#include <cmath>
#include <filesystem>
#include <span>
#include <algorithm>
#include <cstring>

#define CGLTF_IMPLEMENTATION
#include <cgltf/cgltf.h>
#include "../Renderer/external/stbimage/stb_image.h"

#include "Buffer.h"
#include "Utils/Logging.h"
#include "IncludesGl.h"

namespace render
{
    std::array<Model, std::tuple_size_v<decltype(MODEL_IDS)>> g_models;

    struct Vertex
    {
        float pos[3];
        float normal[3];
        float uv[2];
    };

    Model loadGLB(const char *id, const char *path)
    {
        cgltf_options opts{};
        cgltf_data *data = nullptr;
        if (cgltf_parse_file(&opts, path, &data) != cgltf_result_success)
            abort();
        if (cgltf_load_buffers(&opts, data, path) != cgltf_result_success)
            abort();

        //! find corresponding name in file at path
        std::span nodes = {data->nodes, data->nodes_count};
        auto node_it = std::find_if(begin(nodes), end(nodes), [id](cgltf_node &node)
                                    { return std::strcmp(id, node.name) == 0; });
        if (node_it == end(nodes))
        {
            //! no such model exists
            LOGW("No Mesh with id: %s at path: %s", id, path);
            return Model{};
        }

        cgltf_primitive &prim = node_it->mesh->primitives[0]; // first mesh/primitive

        cgltf_accessor *aPos = nullptr, *aNrm = nullptr, *aUv = nullptr;
        for (size_t i = 0; i < prim.attributes_count; i++)
        {
            auto &a = prim.attributes[i];
            if (a.type == cgltf_attribute_type_position)
            {
                aPos = a.data;
            }
            if (a.type == cgltf_attribute_type_normal)
            {
                aNrm = a.data;
            }
            if (a.type == cgltf_attribute_type_texcoord && a.index == 0)
            {
                aUv = a.data;
            }
        }

        std::vector<Vertex> verts(aPos->count);
        for (size_t i = 0; i < aPos->count; i++)
        {
            cgltf_accessor_read_float(aPos, i, verts[i].pos, 3);
            if (aNrm)
            {
                cgltf_accessor_read_float(aNrm, i, verts[i].normal, 3);
            }
            if (aUv)
            {
                cgltf_accessor_read_float(aUv, i, verts[i].uv, 2);
            }
        }
        std::for_each(begin(verts), end(verts), [node_it](Vertex &v)
                      {
            v.pos[0] *= node_it->scale[0];
            v.pos[1] *= node_it->scale[1];
            v.pos[2] *= node_it->scale[2]; });

        std::vector<uint32_t> indices(prim.indices->count);
        for (size_t i = 0; i < indices.size(); i++)
            indices[i] = (uint32_t)cgltf_accessor_read_index(prim.indices, i);

        Model m;
        m.indexCount = (uint32_t)indices.size();

        glCreateVertexArrays(1, &m.vao);
        glCreateBuffers(1, &m.vbo);
        glCreateBuffers(1, &m.ebo);
        glNamedBufferStorage(m.vbo, verts.size() * sizeof(Vertex), verts.data(), 0);
        glNamedBufferStorage(m.ebo, indices.size() * 4, indices.data(), 0);

        glVertexArrayVertexBuffer(m.vao, 0, m.vbo, 0, sizeof(Vertex));
        glVertexArrayElementBuffer(m.vao, m.ebo);
        glEnableVertexArrayAttrib(m.vao, 0);
        glEnableVertexArrayAttrib(m.vao, 1);
        glEnableVertexArrayAttrib(m.vao, 2);
        glVertexArrayAttribFormat(m.vao, 0, 3, GL_FLOAT, GL_FALSE, offsetof(Vertex, pos));
        glVertexArrayAttribFormat(m.vao, 1, 3, GL_FLOAT, GL_FALSE, offsetof(Vertex, normal));
        glVertexArrayAttribFormat(m.vao, 2, 2, GL_FLOAT, GL_FALSE, offsetof(Vertex, uv));
        for (int i = 0; i < 3; i++)
        {
            glVertexArrayAttribBinding(m.vao, i, 0);
        }

        // Base color texture (embedded in the GLB)
        if (prim.material && prim.material->pbr_metallic_roughness.base_color_texture.texture)
        {
            cgltf_image *img = prim.material->pbr_metallic_roughness.base_color_texture.texture->image;
            const uint8_t *bytes = (const uint8_t *)img->buffer_view->buffer->data + img->buffer_view->offset;
            int w, h, ch;
            stbi_uc *px = stbi_load_from_memory(bytes, (int)img->buffer_view->size, &w, &h, &ch, 4);
            glCreateTextures(GL_TEXTURE_2D, 1, &m.tex);
            int levels = 1 + (int)std::floor(std::log2(std::max(w, h)));
            glTextureStorage2D(m.tex, levels, GL_RGBA8, w, h);
            glTextureSubImage2D(m.tex, 0, 0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px);
            glGenerateTextureMipmap(m.tex);
            glTextureParameteri(m.tex, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            stbi_image_free(px);
        }

        cgltf_free(data);
        return m;
    }

    void loadModels()
    {
        std::array<std::pair<const char *, std::filesystem::path>, std::tuple_size_v<decltype(MODEL_IDS)>> model_id_paths;
        model_id_paths[indexOf<"Cube">()] = {"Cube", std::filesystem::path{"Cube.glb"}};
        model_id_paths[indexOf<"TowerGun">()] = {"Gun", std::filesystem::path{"TowerYup.glb"}};
        model_id_paths[indexOf<"TowerBase">()] = {"Holder", std::filesystem::path{"Tower1.glb"}};

        std::filesystem::path models_base_dir = std::filesystem::path{RESOURCES_DIR} / "Models";
        for (std::size_t model_index = 0; model_index < model_id_paths.size(); ++model_index)
        {
            auto [id, path] = model_id_paths[model_index];
            g_models.at(model_index) = loadGLB(id, (models_base_dir / path).c_str());
        }
    }

} // namespace render