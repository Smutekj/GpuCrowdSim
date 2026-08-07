#pragma once

#include "Shader.h"

namespace render
{
    void initBones();
    void deinitBones();
    void bindBonesSSBOs();

    extern std::unique_ptr<ShaderProgram> g_draw_bones_shader;
} //! namespace render
