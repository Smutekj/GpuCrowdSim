#pragma once

#include <Rect.h>
#include <Texture.h>
#include <Transform.h>

#include "System.h"
#include "Components.h"
#include "Systems/System.h"
#include "Utils/Scheduler.h"

class TextureAtlas;
class LayersHolder;
class Assets;
class AtlasEntry;

class AnimationSystem : public SystemI<AnimationSystem, AnimationComponent>
{
public:
    AnimationSystem(LayersHolder &layers, Assets &assets);

    void registerAnimation( Texture &texture,
                           const std::vector<AtlasEntry> &frames,
                           const std::string &id);

    void preUpdate(float dt, EntityArray &entities) {}
    void update(float dt, EntityArray &entities);
    void postUpdate(float dt, EntityArray &entities);

private:
    Rect<float> getNextFrame(AnimationComponent &comp);

private:
    struct FrameData
    {
        Texture * p_texture;
        std::vector<Rect<float>> tex_rects;
    };

    std::unordered_map<std::string, FrameData> m_frame_data;

    LayersHolder &m_layers;
    Assets &m_assets;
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