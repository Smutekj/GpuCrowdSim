#include "SoundSystem.h"

#include <cstring>

#include <SDL.h>

#include "Utils/Logging.h"

#include "Utils/RandomTools.h"

SoundSystem *SoundSystem::p_instance = nullptr;

#define INIT_SOUND 1

SoundSystem::SoundSystem()
{
#if defined INIT_SOUND && INIT_SOUND == 1
    SDL_InitSubSystem(SDL_INIT_AUDIO);
    if (Mix_Init(MIX_INIT_MP3) == 0)
    {
        printf("Mix_Init failed: %s\n", Mix_GetError());
    }
    // Initialize SDL_mixer
    if (Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 4096) < 0)
    {
        printf("SDL_mixer could not initialize! SDL_mixer Error: %s\n", Mix_GetError());
    }

    Mix_VolumeMusic(m_settings.music_volume);
    Mix_Volume(-1, m_settings.effects_volume);
    int numMusic = Mix_GetNumMusicDecoders();
    for (int i = 0; i < numMusic; i++)
    {
        printf("Music decoder: %s\n", Mix_GetMusicDecoder(i));
    }

    int channels_allocated = Mix_AllocateChannels(128);
    LOGI("Allocated %d channesl", channels_allocated);
#endif
}

SoundSystem::~SoundSystem()
{
    for (auto &[id, chunk] : m_chunks)
    {
        Mix_FreeChunk(chunk);
    }
    for (auto &[id, song] : m_songs)
    {
        Mix_FreeMusic(song);
    }
    Mix_CloseAudio();
    Mix_Quit();
    delete p_instance;
}

static constexpr int HARD_CHANNELS_COUNT = 40;   // actually allocated
static constexpr int MAX_VOICES_COUNT = 32;      // soft limit: steal above this
static constexpr int STEAL_FADE_MS_DURATION = 8; //

void SoundSystem::play(const std::string &id, float distance)
{
    auto &sys = get();
    auto it = sys.m_chunks.find(id);
    if (it == sys.m_chunks.end() || !it->second)
    {
        return;
    }

    // rate-limit identical sounds (add: std::unordered_map<std::string, Uint32> m_last_played;)
    Uint32 now = SDL_GetTicks();
    Uint32 &last = sys.m_last_played[id];
    // if (now - last < 40)
    // {
    //     return;
    // }
    // last = now;

    // int ch = Mix_GroupAvailable(-1); // free channel, or -1
    // if (Mix_Playing(-1) >= MAX_VOICES_COUNT)
    // {
    //     int oldest = Mix_GroupOldest(-1);
    //     if (oldest >= 0 && Mix_FadingChannel(oldest) != MIX_FADING_OUT)
    //     {
    //         Mix_FadeOutChannel(oldest, STEAL_FADE_MS_DURATION);
    //     }
    // }

    distance = std::clamp(distance, 0.f, sys.m_max_distance);
    Uint8 dist_i = static_cast<Uint8>((distance / sys.m_max_distance) * 255.f);

    int selected_channel = Mix_PlayChannel(-1, it->second, 0);
    if (selected_channel != -1)
    {
        int result = Mix_SetDistance(selected_channel, dist_i);
        if (result == 0)
        {
            LOGE("Failed to set distance: \n%s", Mix_GetError());
        }
    }
}

void SoundSystem::playMusic(const std::string &id)
{
    if (!p_instance->m_songs.contains(id))
    {
        return;
    }
    int status = Mix_PlayMusic(p_instance->m_songs.at(id), -1);
    printf("Music volume: %d\n", Mix_VolumeMusic(-1));
    printf("Mix_PlayMusic status: %d\n", status);
    printf("Mix_PlayingMusic: %d\n", Mix_PlayingMusic());
    printf("Mix_PausedMusic: %d\n", Mix_PausedMusic());
    printf("Mix_GetError: %s\n", Mix_GetError());
    printf("Still playing after call: %d\n", Mix_PlayingMusic());
}

void SoundSystem::onSongFinished()
{
    std::size_t &song_id = get().m_played_song_id;
    const std::vector<std::string> queue = get().m_song_queue;
    song_id = (song_id + 1) % queue.size();
    Mix_PlayMusic(get().m_songs.at(queue.at(song_id)), 0);
}

void SoundSystem::playMusic()
{
    std::vector<std::string> &queue = get().m_song_queue;
    utils::permute(queue);
    std::size_t song_id = get().m_played_song_id;
    Mix_PlayMusic(get().m_songs.at(queue.at(song_id)), 0);
    Mix_HookMusicFinished(onSongFinished);
}

void SoundSystem::pauseMusic()
{
    if (Mix_PlayingMusic())
    {
        Mix_PauseMusic();
    }
    else if (Mix_PausedMusic())
    {
        Mix_ResumeMusic();
    }
}

void SoundSystem::stopMusic()
{
    if (Mix_PlayingMusic())
    {
        Mix_HookMusicFinished(nullptr);
        Mix_HaltMusic();
    }
}

void SoundSystem::queueMusic(const std::string &id)
{
    if (!p_instance->m_songs.contains(id))
    {
        return;
    }
}

int SoundSystem::getEffectsVolume()
{
    return m_settings.effects_volume;
}
void SoundSystem::setEffectsVolume(float volume_percentage)
{
    m_settings.effects_volume = std::clamp(volume_percentage, 0.f, 1.f) * MIX_MAX_VOLUME;
    Mix_Volume(-1, m_settings.effects_volume);
}
void SoundSystem::setMusicState(bool is_on)
{
    m_settings.music_on = is_on;
    bool music_is_playing = Mix_PlayingMusic();
    if (music_is_playing && !is_on)
    {
        Mix_PauseMusic();
    }
    if (is_on)
    {
        if (!music_is_playing)
        {
            SoundSystem::playMusic();
        }
        else
        {
            Mix_ResumeMusic();
        }
    }
}
void SoundSystem::setSoundState(bool is_on)
{
    m_settings.sound_on = is_on;
    Mix_MasterVolume(is_on ? m_settings.master_volume : 0);
}
void SoundSystem::setSettings(SoundSettings settings)
{
    m_settings = settings;

    setMusicVolume(settings.music_volume);
    setMusicState(settings.music_on);
    setEffectsState(settings.effects_on);
    setEffectsVolume(settings.effects_volume);
    setMasterVolume(settings.master_volume);
    setSoundState(settings.sound_on);
}
SoundSettings SoundSystem::getSettings()
{
    return m_settings;
}
void SoundSystem::setEffectsState(bool is_on)
{
    m_settings.effects_on = is_on;
    if (!is_on)
    {
        Mix_Volume(-1, 0);
    }
    if (is_on)
    {
        Mix_Volume(-1, m_settings.effects_volume);
    }
}
int SoundSystem::getMusicVolume()
{
    return m_settings.music_volume;
}
void SoundSystem::setMusicVolume(float volume_percentage)
{
    m_settings.music_volume = std::clamp((int)(volume_percentage * MIX_MAX_VOLUME), 0, MIX_MAX_VOLUME);
    Mix_VolumeMusic(m_settings.music_volume);
}

void SoundSystem::onChannelFinish(int channel_id)
{
    // SoundSystem::m_channels.at(channel_id).playing = false;
}

void SoundSystem::setMaxDistance(float max_distance)
{
    SoundSystem::get().m_max_distance = max_distance;
}

void SoundSystem::play(const std::string &id)
{
    play(id, 0.f);
}

std::unordered_map<std::string, Mix_Chunk *> SoundSystem::getSounds()
{
    return SoundSystem::get().m_chunks;
}

bool SoundSystem::registerSound(const std::string &id, const unsigned char *data, std::size_t num_bytes)
{
    auto &system = SoundSystem::get();
    SDL_RWops *ops = SDL_RWFromMem((void *)data, num_bytes);
    system.m_chunks[id] = Mix_LoadWAV_RW(ops, 0);
    SDL_RWclose(ops);

    if (!system.m_chunks.at(id))
    {
        LOGE("Failed to load sound effect id: %s!\nSDL_mixer Error: %s\n", id.c_str(), Mix_GetError());
        return false;
    }
    return true;
};

bool SoundSystem::registerMusic(const std::string &id, const unsigned char *data, std::size_t num_bytes, Mix_MusicType type)
{
    auto &system = SoundSystem::get();

    std::vector<unsigned char> &buffer = system.m_song_buffers[id];
    buffer.resize(num_bytes);
    std::memcpy(buffer.data(), data, num_bytes);
    system.m_songs[id] = Mix_LoadMUSType_RW(SDL_RWFromMem((void *)buffer.data(), num_bytes), type, 0);

    if (!system.m_songs.at(id))
    {
        printf("Failed to load music id: %s!\nSDL_mixer Error: %s\n", id.c_str(), Mix_GetError());
        return false;
    }
    system.m_song_queue.push_back(id);
    return true;
};
bool SoundSystem::registerMusic(const std::string &id, const std::filesystem::path &file_path)
{
    auto &system = SoundSystem::get();
    // SoundSystem::get().m_songs[id] = Mix_LoadMUS(file_path.c_str());
    // if (!SoundSystem::get().m_songs.at(id))
    // {
    //     printf("Failed to load music id: %s!\nSDL_mixer Error: %s\n", id.c_str(), Mix_GetError());
    //     return false;
    // }
    return true;
};
bool SoundSystem::registerSound(const std::string &id, std::filesystem::path wav_path)
{
    auto &system = SoundSystem::get();
    SoundSystem::get().m_chunks[id] = Mix_LoadWAV((const char *)wav_path.c_str());
    if (!SoundSystem::get().m_chunks.at(id))
    {
        printf("Failed to load sound effect at path %s\n ! SDL_mixer Error: %s\n", wav_path.c_str(), Mix_GetError());
        return false;
    }
    return true;
}

SoundSystem &SoundSystem::get()
{
    if (!p_instance)
    {
        p_instance = new SoundSystem();
    }
    return *p_instance;
}

void SoundSystem::setMasterVolume(float volume_fraction)
{
    m_settings.master_volume = (int)volume_fraction;
    Mix_MasterVolume(std::clamp((int)(volume_fraction * MIX_MAX_VOLUME), 0, MIX_MAX_VOLUME));
}