#pragma once

#include <cstdint>

#include "GLTypeDefs.h"

class GlBuffer;

namespace gpu_utils
{
    //! Command Dispatch offsets
    struct ComputeDispatchCommand
    {
        uint32_t x = 0;
        uint32_t y = 1;
        uint32_t z = 1;
    };
    struct DrawDispatchCommand
    {
        GLuint count = 6;
        GLuint instance_count = 0;
        GLuint first = 0;
        GLuint base_instance = 0;
    };

    //! \brief updates command buffer
    //! \param command_buffer
    //! \param input_buffer contains number of global_invocations at BYTE OFFSET 0
    //! \param command_buffer_index contains index into commands_array that is written into
    //! \param local_size_x  contains number of global_invocations at BYTE OFFSET 0
    void writeCommand(GlBuffer &commands_array_buffer,
                      GlBuffer &input_buffer,
                      uint32_t command_buffer_index,
                      uint32_t local_size_x);

    //! \brief updates draw command buffer with values instances count from input_buffer
    //! \param command_buffer
    //! \param input_buffer contains number of global_invocations at BYTE OFFSET 0
    //! \param command_buffer_index contains index into commands_array that is written into
    void writeDrawCommand(GlBuffer &draw_commands_array_buffer,
                          GlBuffer &input_buffer,
                          uint32_t command_buffer_index);
}; // namespace gpu_utils;