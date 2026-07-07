#include "Config.h"

GameConfig g_game_config;

GameConfig::GameConfig()
    : max_level_difficulty(20),
      levels_to_increase_difficulty(1),
      speed_increase_per_level(30),
      max_player_speed(260)
{
}