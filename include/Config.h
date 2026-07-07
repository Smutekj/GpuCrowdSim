#pragma once

#include "serializers.h"

struct GameConfig
{
    GameConfig();

    size_t max_level_difficulty;
    int levels_to_increase_difficulty;
    float speed_increase_per_level;
    float max_player_speed;
};
BOOST_DESCRIBE_STRUCT(GameConfig, (), (max_level_difficulty, levels_to_increase_difficulty, speed_increase_per_level, max_player_speed));

extern GameConfig g_game_config;