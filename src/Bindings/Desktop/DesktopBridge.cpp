#include "Bridge.h"

#include <fstream>

#include "PlayerState.h"
#include "Utils/IOUtils.h"
#include "Settings.h"
#include "PlayerState.h"
#include "serializers.h"

Application *p_game = nullptr;

namespace bridge
{

    void notifyGameOver()
    {
    }

    void notifyLevelCompleted(const LevelId &id, int score, float time, bool is_campaign)
    {
    }

    void notifySyncPlayer()
    {
        std::filesystem::path state_path = std::filesystem::path{RESOURCES_DIR} / "PlayerState.json";
        const nlohmann::json state = utils::loadJson(state_path.c_str());

        std::filesystem::path ships_path = std::filesystem::path{RESOURCES_DIR} / "Ships.json";
        const nlohmann::json ships = utils::loadJson(ships_path.c_str());

        loadPlayerState(ships, state);
    }

    void notifySavePlayerState()
    {
        std::filesystem::path state_path = std::filesystem::path{RESOURCES_DIR} / "PlayerState.json";

        std::ofstream file(state_path);

        nlohmann::json state = g_player_state.exportJson();
        state["achievements"] = g_achievements.exportJson();
        state["campaign"] = g_campaign.exportJson();

        file.write(state.dump().c_str(), state.dump().size());
        file.flush();
        file.close();
    }
    void notifySaveSettings()
    {
        std::filesystem::path state_path = std::filesystem::path{RESOURCES_DIR} / "Settings.json";

        std::ofstream file(state_path);

        nlohmann::json game_json = serialize(g_game_settings);
        nlohmann::json sound_json = serialize(g_sound_settings);

        nlohmann::json settings_json;
        settings_json["game"] = game_json;
        settings_json["sound"] = sound_json;

        file.write(settings_json.dump().c_str(), settings_json.dump().size());
        file.flush();
        file.close();
    }

    void notifySyncSettings()
    {
        std::filesystem::path state_path = std::filesystem::path{RESOURCES_DIR} / "Settings.json";

        if (!std::filesystem::exists(state_path))
        {
            return;
        }

        const nlohmann::json settings_json = utils::loadJson(state_path.c_str());

        g_sound_settings = deserialize<SoundSettings>(settings_json.value("sound", nlohmann::json{}));
        g_game_settings = deserialize<GameSettings>(settings_json.value("game", nlohmann::json{}));
    };

    void notifyPlayRewardAd(AdRewardType type)
    {
    }

    void notifyUpdateAchievements()
    {
    }
} // namespace bridge