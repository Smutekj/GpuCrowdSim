#pragma once

#include "boost/describe.hpp"

#define DESCRIBED_ENUM(EnumName, DerivedType, FirstElement, ...) \
    enum class EnumName : DerivedType               \
    {                                               \
        FirstElement = 0,                           \
        __VA_ARGS__                                 \
    };                                              \
    BOOST_DESCRIBE_ENUM(EnumName, FirstElement, __VA_ARGS__);

enum class DifficultyMode
{
    Casual,
    Gamer,
};
BOOST_DESCRIBE_ENUM(DifficultyMode, Casual, Gamer)

struct GameSettings
{
    GameSettings();

    //! game
    DifficultyMode difficulty;
    float speed;
    float button_size;
    bool turn_buttons_visible;

    //! graphics
    bool is_landscape;

    float resolution_scale;
    bool bloom_on;

    bool haptic;
};

BOOST_DESCRIBE_STRUCT(GameSettings, (), (difficulty, speed, button_size, turn_buttons_visible, resolution_scale, bloom_on, haptic))

struct SoundSettings
{
    int effects_volume = 50;
    int music_volume = 50;
    int master_volume = 50;
    bool effects_on = true;
    bool music_on = true;
    bool sound_on = true;
};
BOOST_DESCRIBE_STRUCT(SoundSettings, (), (effects_volume, music_volume, master_volume, effects_on, music_on, sound_on))

extern GameSettings g_game_settings;
extern SoundSettings g_sound_settings;