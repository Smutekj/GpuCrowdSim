#pragma once

#include "Components.h"
#include "System.h"
#include "PostBox.h"


enum class CombatState
{
    Stunned,

    Count,
};

enum class ShieldType
{
    Metal,
    Carbon,
    Energy,
};

enum class DamageType
{
    Physical,
    Light,
    Heat,
    Electric,
    Nuclear,
};

struct DamageEvent
{
    DamageType type;
    float value;
};

enum class StatusType
{
    Timed,
    DamageOverTime,
    Debuff,
    Buff,
};
struct StatusEffect
{
    StatusType type;

    float time;
    float duration;
    float tick_period;

    std::function<void()> on_apply;
    std::function<void()> on_tick;
    std::function<void()> on_remove;
};



class PostOffice;
class GameWorld;
class CombatSystem : public SystemI<CombatSystem, CombatComponent>
{
public:
    CombatSystem(PostOffice &messenger, GameWorld& world);
    CombatSystem(CombatSystem&&other);
    
    void preUpdate(float dt, EntityArray &entities);
    void postUpdate(float dt, EntityArray &entities);
    void update(float dt, EntityArray &entities);


private:
    PostOffice &m_messenger;
    
    PostBox<CombatEvent> m_combat_event_listener;
    std::deque<CombatEvent> m_events;
    GameWorld& m_world;
};
