#pragma once

#include <vector>

#include <glm/vec3.hpp>

struct ModelVertex
{
    glm::vec3 pos;
    glm::vec3 normal;
};  

struct Model
{

    std::vector<glm::vec3> normals;
    std::vector<std::size_t> faces;
    std::vector<glm::vec3> verts;
};