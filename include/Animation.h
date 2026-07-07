#pragma once

#include <filesystem>

#include <Rect.h>
#include <Texture.h>
#include <Transform.h>

#include "Components.h"
#include "Systems/System.h"
#include "Utils/Scheduler.h"

class TextureAtlas;

class AnimationSystem : public SystemI
{
public:
    AnimationSystem(utils::ContiguousColony<AnimationComponent, int> &comps,
                    std::filesystem::path animations_dir,
                    std::filesystem::path animations_data_dir);

    void registerAnimation(TextureAtlas &atlas, const std::string &id);

    virtual void preUpdate(float dt, EntityArray &entities) override {}
    virtual void update(float dt) override;
    virtual void postUpdate(float dt, EntityArray &entities) override {}

private:
    Rect<float> getNextFrame(AnimationComponent &comp);

private:
    struct FrameData
    {
        std::shared_ptr<Texture> p_texture;
        std::vector<Rect<float>> tex_rects;
    };

    utils::ContiguousColony<AnimationComponent, int> &m_components;
    std::unordered_map<std::string, FrameData> m_frame_data;

    std::filesystem::path m_animations_data_dir;
};

class Animation
{

public:
    Animation(utils::Vector2i texture_size, int n_sprites_x, int n_sprites_y,
              float life_time, int n_repeats = 1,
              bool inverted = false);

    void setFrameTime(int new_frame_time);
    void setLifeTime(int new_life_time);
    void setTime(int new_time);
    void update(float dt);
    Rect<float> getCurrentTextureRect() const;

private:
    void animateSprite();

private:
    float m_time = 0;
    float m_frame_time = 5;
    float m_life_time;

    int m_tex_x;
    int m_tex_y;

    int m_sprites_x;
    int m_sprites_y;

    int m_repeats_count = -1;

    int m_dx = -1;
    int m_dy = -1;

    bool m_inverted = false;

    utils::Vector2i m_texture_rect_size;
};

TimedEventId addAnimation(std::function<void(float, int)> animator, float duration, float delay, Scheduler &timers);
TimedEventId scaleAnimation(float duration, float delay, float scale_increase, float &scale, Scheduler &timers);
TimedEventId impulseAnimationDelayed(float duration, float delay, float scale_increase, Transform &trans, Scheduler &timers);
TimedEventId impulseAnimation(float duration,
                              float final_value,
                              float max_value,
                              float &value,
                              Scheduler &timers);
TimedEventId impulseAnimation(float duration,
                              utils::Vector2f final_scale,
                              utils::Vector2f max_scale,
                              Transform &transform,
                              Scheduler &timers);
TimedEventId positionAnimation(float duration, float delay,
                               utils::Vector2f start_pos,
                               utils::Vector2f final_position,
                               utils::Vector2f &position, Scheduler &timers);
TimedEventId scaleAnimation(float duration, float delay, utils::Vector2f final_scale, Transform &transform, Scheduler &timers);

TimedEventId positionAnimation(float duration, float delay,
                               utils::Vector2f start_pos,
                               utils::Vector2f final_position,
                               Transform &transformable, Scheduler &timers);
TimedEventId transformAnimation(float duration,
                                float delay,
                                Transform start_transform,
                                Transform final_transform,
                                Transform &trans,
                                Scheduler &timers);
TimedEventId transformAnimation(float duration,
                                float delay,
                                Transform start_transform,
                                Transform final_transform,
                                std::weak_ptr<Transform> trans,
                                Scheduler &timers);
TimedEventId valueAnimation(float duration, float delay,
                            float final_value,
                            float &value, Scheduler &timers);