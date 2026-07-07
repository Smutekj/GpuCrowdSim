#pragma once

#include <View.h>

#include "Vector2.h"
#include "GameObject.h"

#include "GameStats.h"

enum class GameStage
{
    Free,
    TimeRace,
    Dodge,
    Arena,
    BossFight,
};

enum class DeathCause
{
    TooMuchAlcohol,
    CrashedIntoObject,
    KilledByPlayer,
    Timeout,
};

struct OrientationChangedEvent
{
   int orientation;
};

struct EntityDiedEvent
{
    ObjectType type;
    int id;
    utils::Vector2f where;
};

struct EntityLeftViewEvent
{
    int id;
    View view;
};

struct EntityCreatedEvent
{
    // EntityType type;
    int id;
    utils::Vector2f where;
};
template <class EntityType>
struct NewEntity
{
    std::shared_ptr<EntityType> p_entity;
};

struct NewEntityEvent
{
    int id;
    std::shared_ptr<GameObject> obj;
};

struct EntityLostHealthEvent
{
    int entity_id;
};

struct PlayerNoFuelEvent
{
};


enum class ObjectiveEndCause
{
    Completed,
    Progressed,
    Failed
};

struct QuestProgressedEvent
{
    int id;
};

struct QuestFailedEvent
{
    int id;
};
struct QuestCompletedEvent
{
    int id;
};

struct DamageReceivedEvent
{
    ObjectType cause_type;
    int cause_entity_id;
    ObjectType receiver_type;
    int receiver_id;

    float dmg = 0.f;
};

struct LevelCompletedEvent
{
    GameStage stage;
    int level = 1;
    float time = 0.f;
};

struct HealthChangedEvent
{
    int entity_id;
    float old_hp;
    float new_hp;
};

struct StartedBossFightEvent
{
    int boss_id;
    int boss_fight_id = -1; ///???
};

struct MoneyChangedEvent 
{
    int change = 0;
};
struct PlayerStartedQuestEvent 
{
    int change = 0;
};

struct FuelChangedEvent 
{
    float new_ratio = 0;
};

struct GameOverEvent{
    double time;
    float distance;
    std::string reason;
    Stats stats;
};

enum class ChangeGameStateEvent{
    RestartBasic,
    RestartObstacles,
    Resume,
    Resurrect,
    Settings,
    Exit,
    Shop,
    Pause
};

struct PerfectRunEvent{
   int obstacle_hit_count = 0; 
};