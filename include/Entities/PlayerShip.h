#pragma once

#include <Sprite.h>
#include <Particles.h>

#include "GameObject.h"
#include "Entity.h"
#include "GameDevUI.h"
#include "Bindings/PlayerState.h"
#include "CollisionComponent.h"
#include "PlayerState.h"

class Assets;
class LayersHolder;

enum class BoosterState
{
    Boosting,
    Ready,
    CoolingDown,
    Disabled,
};

struct PlayerCollisionEvent
{
    int id;
    ObjectType type;
    ResolverType resolver;
};

class Ability
{
public:
    enum class State
    {
        Ready,
        CoolingDown,
        On,
        Toggled,
        OutOfResources,
    };

public:
    Ability() = default;
    Ability(float cooldown,
            int max_count,
            float duration,
            std::function<bool(Ability &)> on_use)
        : cooldown(cooldown),
          time(cooldown),
          duration(duration),
          max_count(max_count),
          count(max_count),
          state(State::Ready),
          on_use(on_use)
    {
    }

    void update(float dt)
    {
        time += dt;
        if (state == State::CoolingDown && time >= cooldown)
        {
            state = State::Ready;
        }

        if (state == State::On && duration > 0.f && time > duration)
        {
            is_on = false;
        }
    }

    float getFractionCooldown() const
    {
        if (cooldown < 0.f)
        {
            return 1.f;
        }
        return std::min(time / cooldown, 1.f);
    }

    bool use()
    {
        if (count == 0)
        {
            return false;
        }
        if (cooldown > 0.f && time < cooldown)
        {
            state = State::CoolingDown;
            return false;
        }

        if (count > 0)
        {
            count--;
        }
        time = 0.f;

        return on_use(*this);
    };
    void release()
    {
        on_release(state);
    };

public:
    float duration;

    int count;
    int max_count;
    State state;

    int level = 0;

    std::function<bool(Ability &)> on_use;
    std::function<void(State &)> on_release = [](auto &) {};

    bool is_on = false;

    float cooldown;

private:
    float time;
};

enum class ButtonType
{
    Toggle,
    Click,
};
struct AbilityUI
{
    Ability ability;
    std::string icon_id;
    ButtonType type;
};

class GameWorld;

class PlayerShip : public Entity
{
public:
    struct Spec : public GameObjectSpec
    {
        Spec();

        float slow_factor;
        float boost_factor;
        float angle_vel;
        float max_fuel;
        float fuel_consumption;
        float booster_cooldown;
        float angle_control;
        float control;
        float thruster_force;
        float break_factor;
        float mass;
        float max_hp;
        int money;
    };

public:
    PlayerShip(const Spec &spec);

    void update(float dt);
    void draw(LayersHolder &target, Assets &assets);
    void onCreation();
    void onCollisionWith(EntityId obj, CollisionData &c_data);

    float getHp() const;
    void changeHp(int change);
    void setHp(int value);
    float getHpRatio() const;

    void addFuel(float value);
    float getMaxFuel() const;
    float getFuelRatio() const;

    void onAccelerationDown();
    void onAccelerationUp();
    void onBreakDown();
    void onBreakUp();
    void onBoostDown();
    void onBoostUp();
    void onBoostToggle();
    void onBoostDown2();

    float getBoostCooldownFraction() const;

    void updateFromLevels(const PlayerState &state);

private:
    void speedBoost(float speed_change, float duration = -1);
    void updateBoost(float dt);

    void createAbilities(const PlayerState &state, const ActualShip &ship);

public:
    utils::Vector2f m_impulse_vel = {0, 0};

    bool m_playing = true;

    float m_steering = 1.f;
    float m_acc_sensitivity = 1.f;

    float m_slow_factor = 0.5;
    float m_max_thrust_speed = 150;
    float m_break_factor = 1.f;
    float m_turn_speed_couple_factor = 0.f;
    float m_impulse_decay_factor = 40.f;
    float m_shock_slowdown_factor = 0.5f;

    bool m_breaking = false;
    bool m_accelerating = false;
    bool m_is_turning_left = false;
    bool m_is_turning_right = false;
    bool m_strafing_left = false;
    bool m_strafing_right = false;
    float m_max_angle_vel = 180.f;
    float m_angle_vel_decay = 2.f;
    float m_angle_vel = 0.;

    float m_mass = 1.f;

    BoosterState m_boost_state = BoosterState::Ready;
    bool m_boost_held = false;
    float m_boost_duration = 0.5f;
    float m_boost_thrust_force = 50.f;
    float m_boost_jump_factor = 1.5;
    float m_boost_factor = 2.0f;
    float m_old_vel_boost_factor = 1.3f;

    AbilityType m_ability1 = AbilityType::Count;
    AbilityType m_ability2 = AbilityType::Count;
    std::array<AbilityUI, (int)AbilityType::Count> m_abilities;

    float m_max_fuel = 100.;
    float m_fuel = 100.;
    float m_boost_fuel_consumption = 1.5f;
    float m_fuel_consumption = 1.f;

    float m_max_health;
    float m_health;

    std::string m_ship_sprite_id;

private:
    std::shared_ptr<Particles> m_particles_left;
    std::shared_ptr<Particles> m_particles_right;

    int m_shield_id = -1;

    std::function<Particle(utils::Vector2f)> m_boost_emitter;
    std::function<Particle(utils::Vector2f)> m_basic_emitter;
    std::function<void(Particle &part, float dt)> m_boost_updater;
    std::function<void(Particle &part, float dt)> m_basic_updater;

    friend GameDevUI;
};
