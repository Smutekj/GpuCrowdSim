#pragma once

#include <SDL_mixer.h>

#include <unordered_map>
#include <filesystem>
#include <array>
#include <cassert>
#include <functional>

#include "Settings.h"

struct Channel
{
    int id = 0;
    u_int8_t volume = 69;
    bool playing = false;
};

class SoundSystem
{
    static SoundSystem *p_instance;
    static std::array<Channel, MIX_CHANNELS> m_channels;

private:
    static void onChannelFinish(int channel_id);
    SoundSystem();
    ~SoundSystem();

public:
    static void setMaxDistance(float max_distance);
    static void setEffectsState(bool is_on);
    static void setEffectsVolume(float volume_fraction);
    static int getEffectsVolume();

    static int getMusicVolume();
    static void setMusicState(bool is_on);
    static void setMusicVolume(float volume_fraction);

    static void setMasterVolume(float volume_fraction);
    static void setSoundState(bool is_on);

    static void setSettings(SoundSettings settings);
    static SoundSettings getSettings();

    static void play(const std::string &id);
    static void play(const std::string &id, float distance);

    static void playMusic(const std::string &id);
    static void playMusic();
    static void pauseMusic();
    static void stopMusic();
    static void queueMusic(const std::string &id);

    static std::unordered_map<std::string, Mix_Chunk *> getSounds();

    static bool registerSound(const std::string &id, const unsigned char *data, std::size_t num_bytes);
    static bool registerSound(const std::string &id, std::filesystem::path wav_path);
    static bool registerMusic(const std::string &id, const unsigned char *data, std::size_t num_bytes, Mix_MusicType type = Mix_MusicType::MUS_MP3);
    static bool registerMusic(const std::string &id, const std::filesystem::path &file_path);

public:
    static SoundSystem &get();

private:
    static void onSongFinished();

private:
    inline static SoundSettings m_settings = SoundSettings();

    float m_max_distance = 600.f;
    std::unordered_map<std::string, Mix_Chunk *> m_chunks;

    std::vector<std::string> m_song_queue;
    std::size_t m_played_song_id = 0;
    std::unordered_map<std::string, Mix_Music *> m_songs;
    std::unordered_map<std::string, std::vector<unsigned char>> m_song_buffers;
    std::unordered_map<std::string, Uint32> m_last_played;

    std::vector<unsigned char> m_music_buffer;

};
