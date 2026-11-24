#include "GpuUtils.h"

#include <filesystem>

#include <Buffer.h>
#include <Shader.h>

#include "Utils/LiteralArray.h"

namespace gpu_utils
{
    using namespace utils;

    struct WriteCommandJobGpu
    {
        uint32_t command_id = 0;
        uint32_t local_size_x = 0;
        uint32_t padding1;
        uint32_t padding2;
    };

    constexpr utils::LiteralArray SHADER_IDS = {
        "WriteCommandGeneral",
    };
    static ShaderProgramHolder s_shaders;

    static GlBuffer s_write_job_ubo;
    static bool s_initialized;

    void deinit()
    {
    }
    void init()
    {
        s_write_job_ubo.initialize(GlBufferType::UBO, sizeof(WriteCommandJobGpu));
        glCheckError();

        std::filesystem::path absolute_path = {std::string{RESOURCES_DIR} + "Shaders/enemies/"};

        std::array<std::vector<ShaderRepresentation>, SHADER_IDS.size()> pipelines;
        pipelines[index_of<"WriteCommandGeneral">(SHADER_IDS)] = {
            {ShaderType::Compute, absolute_path / std::filesystem::path{"writeCommandGeneral.comp"}},
        };

        //! load shaders from pipelines
        for (std::size_t shader_index = 0; shader_index < pipelines.size(); ++shader_index)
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

        glCheckError();
        
        s_initialized = true;
    }

    void writeCommand(GlBuffer &commands_array_buffer,
                      GlBuffer &input_buffer,
                      uint32_t command_buffer_index,
                      uint32_t local_size_x)
    {
        if (!s_initialized)
        {
            init();
        }

        WriteCommandJobGpu job_data = {
            .command_id = command_buffer_index,
            .local_size_x = local_size_x,
        };
        s_write_job_ubo.bind(11);
        s_write_job_ubo.setData(sizeof(job_data), &job_data, 0);
        commands_array_buffer.bind(GlBufferType::SSBO, 0);
        input_buffer.bind(GlBufferType::SSBO, 1);
        s_shaders.getShader(index_of<"WriteCommandGeneral">(SHADER_IDS)).use();
        glDispatchCompute(1, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_COMMAND_BARRIER_BIT);
        glCheckError();
    }

    void writeDrawCommand(GlBuffer &draw_commands_array_buffer,
                          GlBuffer &input_buffer,
                          uint32_t command_buffer_index)
    {

        glCopyNamedBufferSubData(input_buffer.getHandle(),
                                 draw_commands_array_buffer.getHandle(),
                                 0,
                                 sizeof(DrawDispatchCommand) * command_buffer_index + offsetof(DrawDispatchCommand, instance_count),
                                 sizeof(uint32_t));
    }

}; //! namespace gpu_utils