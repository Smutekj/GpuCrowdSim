#pragma once

#include <cstdint>
#include <string>
#include <algorithm>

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
    constexpr std::array MODEL_IDS = {
        "Cube",
        "TowerGun",
        "TowerBase"};

    template <std::size_t N>
    struct FixedString
    {
        char data[N]{};
        consteval FixedString(const char (&s)[N]) { std::copy_n(s, N, data); }
        constexpr operator std::string_view() const { return {data, N - 1}; }
    };
    template <FixedString Id>
    consteval uint32_t indexOf()
    {
        constexpr std::string_view sv = Id;
        static_assert(std::count(MODEL_IDS.begin(), MODEL_IDS.end(), sv) == 1, "shader id missing or duplicated");
        return std::find(MODEL_IDS.begin(), MODEL_IDS.end(), sv) - MODEL_IDS.begin();
    }
    consteval uint32_t indexOf(std::string_view id)
    {
        return std::find(MODEL_IDS.begin(), MODEL_IDS.end(), id) - MODEL_IDS.begin();
    }

    void loadModels();

    extern std::array<Model, 3> g_models;

    template <FixedString id_string>
    constexpr Model &getModel()
    {
        return g_models.at(indexOf<id_string>());
    }

} // namespace render