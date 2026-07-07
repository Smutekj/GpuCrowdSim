#include "Bridge.h"

#include <fstream>

#include <emscripten.h>
#include <emscripten/html5.h>

#include "Utils/Logging.h"

#include "PlayerState.h"
#include "Utils/IOUtils.h"
#include "Settings.h"
#include "PlayerState.h"

Application *p_game = nullptr;

namespace bridge
{
    EM_JS(char *, loadFromStorageImpl, (const char *key), {
        var val = localStorage.getItem(UTF8ToString(key));
        if (!val)
        {
            return 0;
        }
        var lengthBytes = lengthBytesUTF8(val) + 1;
        var stringOnWasmHeap = _malloc(lengthBytes);
        stringToUTF8(val, stringOnWasmHeap, lengthBytes);
        return stringOnWasmHeap;
    });
    EM_JS(void, saveToStorageImpl, (const char *key, const char *value), {
        localStorage.setItem(UTF8ToString(key),
                             UTF8ToString(value));
    });
    static std::string loadFromStorage(const std::string &key)
    {
        char *heap_string = loadFromStorageImpl(key.c_str());
        if (!heap_string)
        {
            return "";
        }

        std::string value = heap_string;
        free(heap_string); //! need to free string heap allocated by js, so that we don't forget it??? Is it necessary?
        return value;
    }
    static nlohmann::json loadJsonFromStorage(const std::string &key)
    {
        char *heap_string = loadFromStorageImpl(key.c_str());
        if (!heap_string)
        {
            return nlohmann::json{};
        }

        nlohmann::json json_data = nlohmann::json::parse(heap_string);
        free(heap_string); //! need to free string heap allocated by js, so that we don't forget it??? Is it necessary?
        return json_data;
    }

    void notifySyncSettings() {
    };

    void notifySyncPlayer()
    {
        nlohmann::json state = loadJsonFromStorage("player_state");
        LOGI("Loaded state from local storage: %s", state.dump().c_str());

        std::filesystem::path ships_path = std::string{RESOURCES_DIR} + "Ships.json";
        const nlohmann::json ships = utils::loadJson(ships_path.c_str());

        loadPlayerState(ships, state);
    }

    void notifySavePlayerState()
    {
        nlohmann::json state = g_player_state.exportJson();
        state["achievements"] = g_achievements.exportJson();
        state["campaign"] = g_campaign.exportJson();

        saveToStorageImpl("player_state", state.dump().c_str());
    }

    void notifyPlayRewardAd(AdRewardType type)
    {
    }

    void notifyGameOver()
    {
    }

    void notifyLevelCompleted(const LevelId &id, int score, float time, bool is_campaign)
    {
    }
} // namespace bridge