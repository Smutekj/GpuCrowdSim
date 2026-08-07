#include <IncludesGl.h>
#include <Renderer.h>
#include <Shader.h>
#include <ViewMatrix.h>
#include <PostEffects.h>
#include <Rectangle.h>

#include "Assets.h"
#include "serializers.h"
#include "Bones.h"

namespace render
{
    GLuint s_bones_local_ssbo = 0;
    GLuint s_bones_global_ssbo = 0;

    std::unique_ptr<ShaderProgram> g_animate_shader;
    std::unique_ptr<ShaderProgram> g_draw_bones_shader;

    void initBones()
    {
        //! init shaders
        std::filesystem::path vert_draw_bones_path = std::string{RESOURCES_DIR} + "Shaders/bones/bones.vert";
        std::filesystem::path frag_draw_bones_path = std::string{RESOURCES_DIR} + "Shaders/bones/bones.frag";

        g_draw_bones_shader = std::make_unique<ShaderProgram>();
        g_draw_bones_shader->pushShader(vert_draw_bones_path, ShaderType::Vertex);
        g_draw_bones_shader->pushShader(frag_draw_bones_path, ShaderType::Fragment);
        g_draw_bones_shader->linkShaders();

        //! init ssbos
        glGenBuffers(1, &s_bones_global_ssbo);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, s_bones_global_ssbo);
        glBufferData(GL_SHADER_STORAGE_BUFFER, sizeof(bones::g_animation_bones_world), bones::g_animation_bones_world.data(), GL_STREAM_DRAW);
    }

    void deinitBones()
    {
    }

    void bindBonesSSBOs()
    {
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 10, s_bones_global_ssbo);
        glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(bones::g_animation_bones_world), bones::g_animation_bones_world.data());
        glCheckError();
    }

} // namespace render