#include "PlayerShip.h"
#include "DrawLayer.h"
#include "Assets.h"
#include "GameWorld.h"
#include "Logging.h"
#include "SoundSystem.h"

#include "Utils/RandomTools.h"
#include "Bindings/Bridge.h"

void PlayerShip::createAbilities(const PlayerState &state, const ActualShip &ship)
{
    using ab = AbilityType;
    using State = Ability::State;

    AbilityUI &rocket = m_abilities.at((int)ab::Rocket);
    AbilityUI &boost = m_abilities.at((int)ab::Boost);
    AbilityUI &bomb = m_abilities.at((int)ab::Bomb);
    AbilityUI &boost_smash = m_abilities.at((int)ab::BoostSmash);
    AbilityUI &blast = m_abilities.at((int)ab::Blast);
    AbilityUI &shield = m_abilities.at((int)ab::Shield);
    AbilityUI &break_ability = m_abilities.at((int)ab::Break);
    AbilityUI &shotgun_ability = m_abilities.at((int)ab::Shotgun);

    int rocket_count = (int)ship.ability1Level;
    rocket = {Ability{1.f, rocket_count, -1.f, [this](Ability &ab)
                      {
                          ab.state = State::CoolingDown;
                          return true;
                      }},
              "UIRocket", ButtonType::Click};

    bomb = {Ability{1.f, rocket_count, -1.f, [this](Ability &ab)
                    {
                        if (ab.state == State::Ready)
                        {
                            ab.state = State::Toggled;
                        }
                        else if (ab.state == State::Toggled)
                        {
                            ab.state = State::CoolingDown;
                        }
                        return true;
                    }},
            "UIBomb", ButtonType::Toggle};

    boost = {Ability{-1.f, -1, -1.f, [this](Ability &ab)
                     {
                         if (ab.state == State::Ready)
                         {
                             onBoostDown2();
                             ab.state = State::On;
                         }
                         else if (ab.state == State::On)
                         {
                             onBoostUp();
                             ab.state = State::Ready;
                         }
                         return true;
                     }},
             "BoostButtonActive", ButtonType::Toggle};

    boost_smash = {Ability{3.f, rocket_count, 0.5f, [this](Ability &ab)
                           {
                               if (ab.state == State::Ready)
                               {
                                   ab.state = State::CoolingDown;
                               }
                               return true;
                           }},
                   "BoostButton", ButtonType::Click};
    shield = {Ability{30.f, -1, 10.f, [this](Ability &ab)
                      {
                          if (ab.state == State::Ready)
                          {
                              ab.state = State::CoolingDown;
                          }
                          return true;
                      }},
              "ShieldPickup", ButtonType::Toggle};
    blast = {Ability{3.f, rocket_count, 0.5f, [this](Ability &ab)
                     {
                         if (ab.state == State::Ready)
                         {
                             ab.state = State::CoolingDown;
                         }
                         return true;
                     }},
             "BoostButton", ButtonType::Click};
    break_ability = {Ability{-1.f, -1, -1.f, [this](Ability &ab)
                             {
                                 if (ab.state == State::Ready)
                                 {
                                     onBreakDown();
                                     ab.state = State::Toggled;
                                 }
                                 return true;
                             }},
                     "BreakButton", ButtonType::Toggle};
    break_ability.ability.on_release = [this](State &state)
    {
        if (state == State::Toggled)
        {
            onBreakUp();
            state = State::Ready;
        }
    };
    shotgun_ability = {Ability{1.f, rocket_count, -1.f, [this](Ability &ab)
                               {
                                   ab.state = State::CoolingDown;
                                   return true;
                               }},
                       "UIRocket", ButtonType::Click};
}

void PlayerShip::updateFromLevels(const PlayerState &state)
{
    ActualShip ship = state.getShip();

    m_max_thrust_speed = ship.speed;
    m_max_angle_vel = ship.turn;
    m_max_angle_vel = ship.turn;
    m_angle_vel_decay = -std::log(0.1) / ship.turnControl;

    m_boost_fuel_consumption = ship.boostFuelConsumption;
    m_boost_thrust_force = ship.boostForce;
    m_boost_jump_factor = ship.boostJumpFactor;

    m_fuel = ship.fuel;
    m_max_fuel = m_fuel;

    m_steering = ship.speedControl;
    m_mass = ship.mass;
    m_size = {ship.size};
    m_slow_factor = ship.slowFactor;
    m_break_factor = ship.breakFactor;
    m_ship_sprite_id = ship.ship_sprite_id;

    m_max_health = ship.health;
    // if (m_world->m_systems.has<HealthComponent>(getId()))
    // {
    //     m_world->m_systems.get<HealthComponent>(getId()).hp = m_max_health;
    //     m_world->m_systems.get<HealthComponent>(getId()).max_hp = m_max_health;
    // }

    LOGD("Slow Factor %f Speed control %f", m_slow_factor, m_steering);
    LOGD("Angle Vel %f, turn control: %f", m_max_angle_vel, m_angle_vel_decay);
    LOGD("Boost fuel: %f, Boost Force: %f, Boost Jump: %f", m_boost_fuel_consumption, m_boost_thrust_force, m_boost_jump_factor);

    createAbilities(state, ship);

    m_ability1 = stringToEnum(ship.ability1Id, AbilityType::Rocket);
    m_ability2 = stringToEnum(ship.ability2Id, AbilityType::Rocket);
}

PlayerShip::Spec::Spec()
    : slow_factor(2.5),
      boost_factor(1.5),
      max_fuel(20.),
      fuel_consumption(1.f),
      booster_cooldown(2.f),
      control(2.5f),
      thruster_force(75.f),
      break_factor(0.5),
      angle_control(10),
      mass(1.f),
      max_hp(25),
      money(0)
{
    size = {12.};
    obj_type = ObjectType::PlayerShip;
    max_speed = 300;
}

PlayerShip::PlayerShip(GameWorld &world, const Spec &spec, int ent_id)
    : GameObject(&world, spec, ent_id, ObjectType::PlayerShip),
      m_angle_vel(0.f),
      m_max_fuel(spec.max_fuel),
      m_fuel(spec.max_fuel),
      m_fuel_consumption(spec.fuel_consumption),
      m_max_health(spec.max_hp),
      m_max_thrust_speed(100),
      m_break_factor(spec.break_factor),
      m_angle_vel_decay(spec.angle_control),
      m_steering(spec.control),
      m_slow_factor(spec.slow_factor)
{
    onCreation();
}

void PlayerShip::update(float dt)
{
    bool is_boosting = m_boost_state == BoosterState::Boosting;
    m_fuel = std::max(m_fuel - m_accelerating * (1 * is_boosting + 1) * m_fuel_consumption * dt, 0.001f);

    fixAngle();

    for (auto &ability_data : m_abilities)
    {
        ability_data.ability.update(dt);
    }

    m_vel += is_boosting * m_boost_thrust_force * utils::angle2dir(m_angle) * dt;

    float turn_dir = m_is_turning_right - m_is_turning_left;

    float slow_factor = m_slow_factor + m_break_factor * m_breaking;

    float thruster_force = m_max_thrust_speed * slow_factor * (m_accelerating || m_strafing_left || m_strafing_right);
    thruster_force -= m_breaking * (thruster_force);
    thruster_force *= m_playing;

    m_impulse_vel += m_acc * dt;

    bool is_turning = m_is_turning_left != m_is_turning_right;

    float strafe_dir = m_strafing_left - m_strafing_right;

    float current_speed = utils::norm(m_vel);
    Vec2 dir = m_vel;
    dir /= current_speed + 0.00001;
    Vec2 target_dir = utils::angle2dir(m_angle + strafe_dir * (90 - 45 * m_accelerating));
    Vec2 target_vel = (thruster_force / slow_factor) * target_dir;
    Vec2 dir_change = (target_dir - dir);

    Vec2 vel_in_dir = target_dir * utils::norm(m_vel);
    Vec2 vel_out_dir = m_vel - vel_in_dir;
    Vec2 turning = -(vel_out_dir)*slow_factor * m_steering;

    Vec2 drag = -vel_in_dir * slow_factor;
    Vec2 thrust = thruster_force * target_dir;

    m_acc = (turning + thrust) + drag;

    Vec2 perp_dir = {-target_dir.y, target_dir.x};
    // if (m_strafing_right)
    // {
    //     thruster_force = m_max_thrust_speed * slow_factor;
    //     m_acc -= perp_dir * thruster_force;
    // }
    // if (m_strafing_left)
    // {
    //     thruster_force = m_max_thrust_speed * slow_factor;
    //     m_acc += perp_dir * thruster_force;
    // }
    m_vel += m_acc * dt + m_impulse_vel;
    m_impulse_vel -= m_impulse_vel * m_impulse_decay_factor * dt;

    float turn_moment = m_max_angle_vel * m_angle_vel_decay;
    m_angle_vel += (-turn_dir * turn_moment - m_angle_vel_decay * m_angle_vel - turn_dir * utils::norm(vel_out_dir) * m_turn_speed_couple_factor) * dt;
    setAngle(m_angle + m_angle_vel * dt); // physics turning

    m_acc = {0.f};

    m_particles_left->setSpawnPos(m_pos - m_size.x / 2. * utils::angle2dir(m_angle + 40));
    m_particles_left->update(dt);
    m_particles_right->setSpawnPos(m_pos - m_size.x / 2. * utils::angle2dir(m_angle - 40));
    m_particles_right->update(dt);

    if (m_fuel <= 0.0015f && m_playing)
    {
        m_world->p_messenger->send(PlayerNoFuelEvent{});
    }
}

void PlayerShip::onCollisionWith(GameObject &obj, CollisionData &c_data)
{
    GameObject::onCollisionWith(obj, c_data);
    m_world->p_messenger->send(PlayerCollisionEvent{.id = obj.getId(), .type = obj.getType(), .resolver = c_data.other_type});
}

void PlayerShip::draw(LayersHolder &layers, Assets &assets)
{
    auto &target = layers.getCanvas("Unit");
    auto &shiny_target = layers.getCanvas("Bloom");

    Sprite ship_sprite = assets.atlases.getSprite("PlayerShip3");
    float aspect = ship_sprite.getAspect();
    ship_sprite.setPosition(m_pos);
    ship_sprite.setScale(m_size.x / 2.f / aspect, m_size.x / 2.f);
    ship_sprite.setRotation(utils::radians(m_angle));
    target.drawSprite(ship_sprite);

    if (m_boost_state == BoosterState::Boosting)
    {
        m_particles_left->setEmitter(m_boost_emitter);
        m_particles_right->setEmitter(m_boost_emitter);
        m_particles_left->setUpdater(m_boost_updater);
        m_particles_right->setUpdater(m_boost_updater);
    }
    else
    {
        m_particles_left->setEmitter(m_basic_emitter);
        m_particles_right->setEmitter(m_basic_emitter);
        m_particles_left->setUpdater(m_basic_updater);
        m_particles_right->setUpdater(m_basic_updater);
    }
    if (m_playing && (m_accelerating || m_strafing_left || m_strafing_right))
    {
        m_particles_left->draw(shiny_target);
        m_particles_right->draw(shiny_target);
    }
}

void PlayerShip::onAccelerationDown()
{
}

void PlayerShip::onAccelerationUp()
{
}

void PlayerShip::onBreakDown()
{
    m_breaking = true;
}

void PlayerShip::onBreakUp()
{
    m_breaking = false;
}

void PlayerShip::onBoostDown2()
{
    m_vel += (m_max_thrust_speed * m_boost_jump_factor) * utils::angle2dir(m_angle);
    m_boost_state = BoosterState::Boosting;
}

void PlayerShip::onBoostToggle()
{
    if (m_boost_state == BoosterState::Boosting)
    {
        onBoostUp();
    }
    else
    {
        onBoostDown2();
    }
}

void PlayerShip::onBoostUp()
{
    m_boost_state = BoosterState::Ready;
}

void PlayerShip::onCreation()
{
    CollisionComponent c_comp(ResolverType::Player, {{-1, -1}, {-0.2, -1}, {1, -0.3}, {1, +0.3}, {-0.2, 1}, {-1, 1}});
    TimedEventComponent t_comp;
    HealthComponent h_comp = {m_max_health, m_max_health, 0};
    PhysicsComponent p_comp = {.mass = 1, .moment_of_inertia = std::numeric_limits<float>::infinity(), .angle_vel = 0};
    // AnimationComponent a_comp = {.id = AnimationId::FrontShield2, .cycle_duration = 0.25f};

    // m_world->m_systems.addEntity(getId(), c_comp, t_comp, h_comp, p_comp);

    m_particles_left = std::make_unique<Particles>(60);
    m_particles_right = std::make_unique<Particles>(60);

    m_particles_left->setShader("roundedRect");
    m_particles_right->setShader("roundedRect");

    m_basic_emitter = [this](utils::Vector2f spawn_pos)
    {
        Particle new_part;
        new_part.life_time = 0.1;
        new_part.pos = spawn_pos;
        new_part.scale = {0.5f};
        Vec2 vel_perp = {m_vel.y, -m_vel.x};
        new_part.color = Color(2, 1., 1, 1.);
        new_part.vel = -0.005 * m_vel + 0.2 * vel_perp * utils::randf(-1.f, 1.f);
        return new_part;
    };
    m_boost_emitter = [this](utils::Vector2f spawn_pos)
    {
        Particle new_part;
        new_part.life_time = 0.2;
        new_part.pos = spawn_pos;
        new_part.scale = {1.f};
        Vec2 vel_perp = {m_vel.y, -m_vel.x};
        new_part.color = Color(0, 1., 0, 1.);
        new_part.vel = 0.001 * m_vel + 0.05 * vel_perp * utils::randf(-1.f, 1.f);
        return new_part;
    };

    m_basic_updater = [](Particle &part, float dt)
    {
        part.vel += (part.acc - part.vel * 5.) * dt;
        part.pos = part.pos + part.vel * dt;
        part.angle += utils::randf(-0.f, 30.f) * dt;
        part.color = part.color + (Color(5.f, 0.3f, 0.3, 1.0f) - part.color) * dt / part.life_time;
        part.scale += utils::Vector2f{0.05, 0.05} * dt;

        float fall_off_time_threshold = part.life_time * 0.3f;
        float alpha = (part.life_time - part.time) / (part.life_time - fall_off_time_threshold);
        part.color.a = std::clamp(alpha, 0.f, 1.f);
    };
    m_boost_updater = [](Particle &part, float dt)
    {
        part.vel += part.acc * dt;
        part.pos = part.pos + part.vel * dt;
        part.angle += utils::randf(-5.f, 5.f);

        part.scale += utils::Vector2f{0.05} * dt;

        float fall_off_time_threshold = part.life_time * 0.3f;
        float alpha = (part.life_time - part.time) / (part.life_time - fall_off_time_threshold);
        part.color.a = std::clamp(alpha, 0.f, 1.f);
    };
    m_basic_emitter = [this](utils::Vector2f pos) -> Particle
    {
        Particle p;
        p.life_time = 0.1;
        p.pos = pos + utils::randf(-m_size.x / 20.f, m_size.x / 20.f);
        Vec2 dir = utils::angle2dir(m_angle);
        Vec2 perp_dir = {dir.y, -dir.x};
        p.vel = -dir  + perp_dir * utils::randf(-1, 1) * 0.5 + m_vel;
        p.color = Color(2., 1., 0., 1.);
        p.scale = m_size / 20.f;
        return p;
    };
    // m_booster.setUpdater([this](Particle &p, float dt)
    //                      {
    // p.pos += p.vel * dt;
    // p.color = p.color + (Color(2., 2., 0., 1.) - p.color) * dt;
    // p.scale += Vec2{5.f}*dt; });

    m_particles_left->setPeriod(0.2 / 60);
    m_particles_right->setPeriod(0.2 / 60);
    m_particles_left->setEmitter(m_basic_emitter);
    m_particles_right->setEmitter(m_basic_emitter);
    m_particles_left->setUpdater(m_basic_updater);
    m_particles_right->setUpdater(m_basic_updater);
}

void PlayerShip::fixAngle()
{
    if (m_angle < -180.f)
    {
        m_angle = 180.f;
    }
    else if (m_angle > 180.f)
    {
        m_angle = -180.f;
    }
}

float PlayerShip::getBoostCooldownFraction() const
{
    return 1.f; // std::clamp(m_boost_time, 0.f, m_boost_cooldown) / m_boost_cooldown;
}

void PlayerShip::updateBoost(float dt)
{
}

void PlayerShip::changeHp(int change)
{
    // m_world->m_systems.get<HealthComponent>(getId()).hp += change;
    m_world->p_messenger->send(HealthChangedEvent{
        .entity_id = getId(),
        .old_hp = getHp() - change,
        .new_hp = getHp(),
    });
}

void PlayerShip::setHp(int value)
{
    // m_world->m_systems.get<HealthComponent>(getId()).hp = value;
}

float PlayerShip::getHp() const
{
    // if (m_world->m_systems.has<HealthComponent>(getId()))
    // {
    //     return m_world->m_systems.get<HealthComponent>(getId()).hp;
    // }
    return 0.;
}

float PlayerShip::getHpRatio() const
{
    // if (m_world->m_systems.has<HealthComponent>(getId()))
    // {
    //     auto &comp = m_world->m_systems.get<HealthComponent>(getId());
    //     return comp.hp / comp.max_hp;
    // }
    return m_health / m_max_health;
}

float PlayerShip::getFuelRatio() const
{
    return m_fuel / m_max_fuel;
}

void PlayerShip::addFuel(float value)
{
    m_fuel += value;
    m_fuel = std::min(m_fuel, m_max_fuel);

    m_world->p_messenger->send(FuelChangedEvent{
        .new_ratio = m_fuel / m_max_fuel});
}

float PlayerShip::getMaxFuel() const
{
    return m_max_fuel;
}
