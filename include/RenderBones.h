#pragma once

#include "Shader.h"

namespace render
{
    void initBones();
    void deinitBones();
    void bindBonesSSBOs();

    extern ShaderProgram *g_draw_bones_shader;
} //! namespace render
