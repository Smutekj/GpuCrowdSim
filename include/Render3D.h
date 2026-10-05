#pragma once

#include <cstdint>

#include "GLTypeDefs.h"

struct Model
{
    GLuint vao = 0;
    GLuint vbo = 0;
    GLuint ebo = 0;
    GLuint tex = 0;
    uint32_t indexCount = 0;
};

namespace render
{
    Model loadGLB(const char *path);

} // namespace render