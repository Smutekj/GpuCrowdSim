
#pragma once

#include "boost/describe.hpp"

#include "Vector2.h"
#include "Particles.h"
#include "Rect.h"
#include "Color.h"
#include "Sprite.h"
#include "ObjectRegistry.h"

class GameObject;

struct SpriteSpec
{
    std::string texture_id;
    std::string layer_id = "Unit";
    std::string shader_id = "";
    ColorByte color = {255, 255, 255, 255};
    Recti tex_rect = {0, 0, 1, 1};
    utils::Vector2i tex_size = {1, 1};
    bool scalable = false;
};

struct HealthComponent
{
    float max_hp;
    float hp = max_hp;
    float hp_regen;
};

struct TimedEventComponent
{
    std::size_t event_id = 0; 
};

enum class ComponentId
{
    Boid,
    Shield,
    Hp
};

enum class AnimationId
{
    Shield,
    FrontShield,
    FrontShield2,
    BlueExplosion,
    PurpleExplosion,
    GermanFlag,
    GreenBeam,
};

struct AnimationComponent
{
    std::string id;
    unsigned int texture_id = 0;
    float time = 0.;
    float cycle_duration = 1.;
    int current_frame_id = 0;
    int n_repeats_left = 1;
    Rect<float> tex_rect = {0, 0, 0, 0};
    utils::Vector2i texture_size = {1, 1};
};

class Renderer;
struct SpriteComponent
{
    Renderer *p_canvas = nullptr;
    char shader_id[16] = "SpriteDefault";
    Sprite sprite;
};

struct TransformComponent
{
    std::shared_ptr<GameObject> p_entity;

    utils::Vector2f target_pos;
    utils::Vector2f target_size;
    float target_angle;

    float duration = 1.f;
};

struct PathStep
{
    utils::Vector2f target;
    float speed = 50.f;
    float delay = 0.f;
    float distance_slowdown = 0.f;
};
BOOST_DESCRIBE_STRUCT(PathStep, (), (target, speed, delay, distance_slowdown));

struct Path
{
    bool cyclic = true;
    bool reversed = false;
    std::vector<PathStep> steps;

    std::size_t stepsCount() const
    {
        return steps.size();
    }

    int getNextStepId(int current_path_id)
    {
        int path_delta_id = 1 - 2 * reversed;
        current_path_id += path_delta_id;

        if (current_path_id >= stepsCount())
        {
            if (cyclic)
            {
                current_path_id = 0;
            }
            else
            {
                // reversed = !reversed;
                current_path_id = stepsCount() - 2;
            }
        }
        if (current_path_id < 0)
        {
            if (cyclic)
            {
                current_path_id = stepsCount() - 1;
            }
            else
            {
                // reversed = !reversed;
                current_path_id = 1;
            }
        }
        return current_path_id;
    }
};
BOOST_DESCRIBE_STRUCT(Path, (), (cyclic, steps));

struct PathComponent
{
    Path path;
    int current_step = 0;
    std::function<void(GameObject &)> on_reaching_end = [](GameObject &) {};
};

struct TextureSpec
{
    std::string id;
    std::string path;
    TextureOptions options;
};
BOOST_DESCRIBE_STRUCT(TextureOptions, (), (wrap_x, wrap_y));
BOOST_DESCRIBE_STRUCT(TextureSpec, (), (id, path, options));

struct BoidComponent
{
    utils::Vector2f target_pos = {0, 0};
    utils::Vector2f pos = {0, 0};
    utils::Vector2f vel = {0, 0};
    utils::Vector2f acc = {0, 0}; //! resulting acceleration;
    float avoid_radius = 35.f;
    float align_radius = 45.f;
    float avoid_strength = 250.f;
    float align_strength = 100.f;
};

struct TargetComponent
{
    GameObject *p_target = nullptr;
    utils::Vector2f target_pos;
    float targetting_strength = 1.f;
    float target_radius = 100.f; //! how close do i want to reach the target (negative to always follow the target)
    std::function<void()> on_reaching_target = []() {};
    bool target_reached = false;
};

struct AvoidMeteorsComponent
{
    utils::Vector2f target_pos = {0, 0};
    utils::Vector2f pos = {0, 0};
    utils::Vector2f vel = {0, 0};
    utils::Vector2f acc = {0, 0}; //! resulting acceleration;
    float avoid_strength = 1000.f;
    float radius = 50.f;
};

struct EntityDestructionComponent
{
    std::function<void(GameObject &)> on_death = [](auto &) {};
};