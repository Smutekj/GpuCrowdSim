#include "Settings.h"

GameSettings g_game_settings;
SoundSettings g_sound_settings;

GameSettings::GameSettings()
    : difficulty(DifficultyMode::Gamer),
      speed(1.f),
      button_size(1.f),
      turn_buttons_visible(true),
      is_landscape(false),
      resolution_scale(1),
      bloom_on(true),
      haptic(true)
{
}