#pragma once

#include <filesystem>
#include <variant>

#include <View.h>

#include "Vector2.h"
#include "GameObject.h"
#include "GameStats.h"
#include "Entity.h"

struct EntityDiedEvent
{
    EntityId id;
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

struct HealthChangedEvent
{
    int entity_id;
    float old_hp;
    float new_hp;
};

struct FuelChangedEvent
{
    float new_ratio = 0;
};

struct GameOverEvent
{
    double time;
    float distance;
    std::string reason;
    Stats stats;
};

struct ResumeStateEvent
{
};

struct SelectGameStateEvent
{
};

struct ResurrectStateEvent
{
};

struct StartGameStateEvent
{
    std::filesystem::path savefile_path;
};

struct EditSaveStateEvent
{
    std::filesystem::path savefile_path;
};

struct SettingsStateEvent
{
};

struct ExitStateEvent
{
};

struct EditorStateEvent
{
};

struct PauseStateEvent
{
};

struct PlayStateEvent
{
};

using StateChangeEvent = std::variant<
    ResumeStateEvent,
    ResurrectStateEvent,
    StartGameStateEvent,
    SelectGameStateEvent,
    EditSaveStateEvent,
    SettingsStateEvent,
    ExitStateEvent,
    EditorStateEvent,
    PauseStateEvent,
    PlayStateEvent>;


struct KillEntityMessage
{
    EntityId id;
};

using MessageEvent =
    std::variant<KillEntityMessage>;