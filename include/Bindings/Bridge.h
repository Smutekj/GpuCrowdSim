#pragma once

#include "PlayerState.h"

class Application;
extern Application *p_game;
class LevelId;

namespace bridge
{
    bool initSwappy();
    void notifyLevelCompleted(const LevelId& id, int score, float time, bool is_campaign);
    void notifySyncPlayer();
    void notifySavePlayerState();
    void notifySyncSettings();
    void notifySaveSettings();
    void notifyGameOver();
    void notifyPlayRewardAd(AdRewardType type);
}
