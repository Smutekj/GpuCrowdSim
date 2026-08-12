#include "Animation.h"

#include <nlohmann/json.hpp>
#include <fstream>
#include <numeric>
#include <filesystem>

#include "DrawLayer.h"

#include "TextureAtlas.h"
#include "IOUtils.h"
#include "Assets.h"

using json = nlohmann::json;

AnimationSystem::AnimationSystem(LayersHolder &layers,
                                 Assets &assets)
    : m_layers(layers),
      m_assets(assets)
{
}

void AnimationSystem::registerAnimation(Texture &texture,
                                        const std::vector<AtlasEntry> &frames,
                                        const std::string &id)
{
    int min_num = std::numeric_limits<int>::max();
    std::vector<int> frame_nums;

    for (const auto &[tex_id, texrect, filename_literal] : frames)
    {
        std::string filename = {filename_literal};
        auto id_pos = filename.find_last_not_of("0123456789");

        if (id_pos == std::string::npos)
        {
            id_pos = 0;
        }
        else
        {
            id_pos++; //! the first number is one to the right
        }
        frame_nums.push_back(std::stoi(filename.substr(id_pos)));
        min_num = std::min(frame_nums.back(), min_num);
    }
    std::for_each(frame_nums.begin(), frame_nums.end(), [min_num](auto &num)
                  { num -= min_num; });

    m_frame_data[id] = {&texture, {}};

    //! add texrect info
    auto &rects = m_frame_data.at(id).tex_rects;
    rects.resize(frame_nums.size());
    int i = 0;
    for (auto &[frame_id, rect, _] : frames)
    {
        rects.at(frame_nums[i]) = rect;
        i++;
    }
}

void AnimationSystem::update(float dt, EntityArray &entities)
{
    auto comps = m_components;
    for (auto it = begin(comps); it != end(comps); ++it)
    {
        auto &[comp, entity_id] = *it;
        comp.tex_rect = m_frame_data.at(comp.id).tex_rects.at(comp.current_frame_id);
        comp.texture_size = m_frame_data.at(comp.id).p_texture->getSize();
        comp.time += dt;
        float frame_duration = comp.cycle_duration / m_frame_data.at(comp.id).tex_rects.size();
        if (comp.time > frame_duration)
        {
            comp.time = 0.;
            comp.tex_rect = getNextFrame(comp);
            if (comp.current_frame_id == 0)
            {
                comp.n_repeats_left--;
            }
        }
    }
}

void AnimationSystem::postUpdate(float dt, EntityArray &entities)
{
    auto comps = m_components;
    for (auto it = begin(comps); it != end(comps); ++it)
    {
        auto &[comp, entity_id] = *it;
        Entity &entity = entities.at(entity_id);
        Sprite sprite;
        sprite.m_texture_handles = {comp.texture_id, 0};
        sprite.m_tex_rect = comp.tex_rect;
        sprite.m_tex_size = comp.texture_size;
        sprite.setPosition(entity.pos);
        sprite.setScale(entity.scale);
        sprite.setRotation(utils::dir2angle(entity.orient));
        m_layers.getCanvas("UnitTop").drawSprite(sprite);
    }
}

Rect<float> AnimationSystem::getNextFrame(AnimationComponent &comp)
{
    auto &frames = m_frame_data.at(comp.id).tex_rects;
    auto frame_count = frames.size();
    comp.texture_size = m_frame_data.at(comp.id).p_texture->getSize();
    comp.texture_id = m_frame_data.at(comp.id).p_texture->getHandle();
    comp.current_frame_id = (comp.current_frame_id + 1) % frame_count;
    return frames.at(comp.current_frame_id);
}

TimedEventId addAnimation(std::function<void(float, int)> animator, float duration, float delay, Scheduler &timers)
{
    auto wrapper = [animator](float t, int c) -> bool
    {
        animator(t, c);
        return true;
    };
    auto id = timers.addInfiniteEvent(wrapper, 0.f, delay);
    //! remove animation after finishing
    timers.addEvent([id, &timers](float t, int c)
                    { timers.cancelEvent(id); return true; },
                    0, duration + delay);

    return id;
}

void interpolate(Transform &changee, const Transform &start, const Transform &end, float x)
{
    changee.setPosition(start.getPosition() + x * (end.getPosition() - start.getPosition()));
    changee.setScale(start.getScale() + x * (end.getScale() - start.getScale()));
    changee.setRotation(start.getRotation() + x * (end.getRotation() - start.getRotation()));
}

TimedEventId transformAnimation(float duration,
                                float delay,
                                Transform start_transform,
                                Transform final_transform,
                                Transform &trans,
                                Scheduler &timers)
{

    return addAnimation([&trans, start_transform, final_transform, duration, delay](float t, int c)
                        {
                            float x = std::min(t / (duration), 1.f);
                            interpolate(trans, start_transform, final_transform, x); },
                        duration, delay, timers);
}

TimedEventId transformAnimation(float duration,
                                float delay,
                                Transform start_transform,
                                Transform final_transform,
                                std::weak_ptr<Transform> trans,
                                Scheduler &timers)
{

    return addAnimation([trans, start_transform, final_transform, duration, delay](float t, int c)
                        {
                        auto p_trans = trans.lock();
                        if(!p_trans)
                        {
                            return;
                        }
                            float x = t / (duration);
                            interpolate(*p_trans, start_transform, final_transform, x); },
                        duration, delay, timers);
}

TimedEventId scaleAnimation(float duration, float delay, float scale_increase, float &scale, Scheduler &timers)
{
    return addAnimation([&timers, &scale, duration, scale_increase, delay](float t, int c)
                        {
                            float max_scale = 1 + scale_increase ;
                            float x = t / (duration / 2.f);
                            scale = t < duration/2 ? 1. + scale_increase*(x)  : max_scale  - (scale_increase)*(x - 1.f); },
                        duration, delay, timers);
}
TimedEventId scaleAnimation(float duration, float delay, utils::Vector2f final_scale, Transform &transform, Scheduler &timers)
{
    Transform final_transform = transform;
    final_transform.setScale(final_scale);
    auto run_animation =
        [&timers, &transform, final_transform, duration]()
    {
        return transformAnimation(duration, 0.f, transform, final_transform, transform, timers);
    };
    return timers.runDelayed(run_animation, delay).getId();
}

TimedEventId impulseAnimation(float duration, utils::Vector2f final_scale, utils::Vector2f max_scale, Transform &transform, Scheduler &timers)
{
    auto old_scale = transform.getScale();
    return addAnimation([&timers, &transform, old_scale, max_scale, final_scale, duration](float t, int c)
                        {
                            float x = t / (duration / 2.f);
                            x = 1.f - std::abs(x - 1.f);
                            auto scale_forward = old_scale + (max_scale - old_scale) * x;
                            auto scale_back = max_scale + (final_scale - max_scale)* (1.f - x);
                            transform.setScale(t > duration/2.f ? scale_back : scale_forward); },
                        duration, 0.f, timers);
}
TimedEventId impulseAnimationDelayed(float duration, float delay, float scale_increase, Transform &trans, Scheduler &timers)
{
    auto old_scale = trans.getScale();
    return addAnimation([&timers, &trans, old_scale, duration, scale_increase](float t, int c)
                        {
                            float max_scale = 1 + scale_increase;
                            float x = t / (duration / 2.f);
                            float scale = t < duration / 2 ? 1. + scale_increase * (x) : max_scale - (scale_increase) * (x - 1.f);
                            trans.setScale(old_scale * scale); },
                        duration, delay, timers);
}

TimedEventId impulseAnimation(float duration, float final_value, float max_value, float &value, Scheduler &timers)
{

    auto impulse = [&timers, &value, final_value, old_value = value, duration, max_value](float t, int c)
    {
        float x = t / (duration / 2.f);
        x = 1.f - std::abs(x - 1.f);
        auto scale_forward = old_value + (max_value - old_value) * x;
        auto scale_back = max_value + (final_value - max_value) * (1.f - x);
        value = t > duration / 2.f ? scale_back : scale_forward;
    };

    return addAnimation(impulse, duration, 0.f, timers);
}
TimedEventId positionAnimation(float duration, float delay,
                               utils::Vector2f start_position,
                               utils::Vector2f final_position,
                               Transform &transformable, Scheduler &timers)
{
    Transform start_trans = transformable;
    start_trans.setPosition(start_position);
    Transform final_trans = transformable;
    final_trans.setPosition(final_position);
    return transformAnimation(duration, delay, start_trans, final_trans, transformable, timers);
}
TimedEventId valueAnimation(float duration, float delay,
                            float final_value,
                            float &value, Scheduler &timers)
{
    return addAnimation([&timers, &value, duration, start_value = value, final_value](float t, int c)
                        { value = start_value + t / duration * (final_value - start_value); },
                        duration, delay, timers);
}

TimedEventId positionAnimation(float duration, float delay,
                               utils::Vector2f start_pos,
                               utils::Vector2f final_position,
                               utils::Vector2f &position, Scheduler &timers)
{
    return addAnimation([&timers, &position, duration, start_pos, final_position, delay](float t, int c)
                        { 
                            float time_left = duration - t;
                            position = start_pos + t / duration * (final_position - start_pos); },
                        duration, delay, timers);
}
