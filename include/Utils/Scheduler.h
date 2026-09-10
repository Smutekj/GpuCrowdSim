#pragma once

#include <functional>
#include <queue>
#include <limits>

using TimedEventId = std::size_t;
inline static constexpr TimedEventId NULL_TIME_EVENT = std::numeric_limits<TimedEventId>::max();

class Scheduler;

struct TimedEventBuilder
{
    TimedEventBuilder(Scheduler &timers, std::size_t event_id);

    std::size_t finally(std::function<void()> callback,
                        float period = 0.f,
                        float delay = 0.f,
                        int repeat_count = 1);

    TimedEventBuilder then(
        std::function<bool(float, int)> callback,
        float period,
        float delay,
        int repeat_count);

    std::size_t getId() const;

public:
    std::size_t root_event_id;

private:
    std::size_t event_id;
    Scheduler &m_timers;
};

class Scheduler
{
    struct TimedEvent
    {
        std::function<bool(float, int)> callback;

        float period;
        float delay = 0.f;
        int repeats_count = 1;
        int max_repeats_count = 1;

        int p_next = -1;
        std::size_t head_id = NULL_TIME_EVENT;

        bool paused = false;
        bool canceled = false;
    };

    struct TimedEventData
    {
        std::size_t id;
        double fire_time;
    };

    struct CompareByFireTime
    {
        bool operator()(const TimedEventData &e1, const TimedEventData &e2)
        {
            return e1.fire_time > e2.fire_time;
        }
    };

    friend TimedEventBuilder;

public:
    std::size_t createEvent(std::function<bool(float, int)> callback,
                            float period,
                            float delay,
                            int repeat_count);

    TimedEventBuilder addEvent(std::function<bool(float, int)> callback,
                               float period,
                               float delay = 0.f,
                               int repeat_count = 1);

    TimedEventBuilder runDelayed(std::function<void()> callback,
                                 float delay);

    std::size_t addInfiniteEvent(std::function<bool(float, int)> callback,
                                 float period,
                                 float delay);

    void cancelEvent(TimedEventId event_id);
    bool isCanceled(TimedEventId event_id) const;

    bool pauseEvent(TimedEventId id);
    bool resumeEvent(TimedEventId id);
    bool contains(TimedEventId id)const;

    void update(float dt);

    void clear();

private:
    void freeEvent(TimedEventId event_id);

private:
    std::array<TimedEvent, 2000> m_event_pool;
    std::size_t m_event_count = 0;
    std::size_t m_max_event_count = 0;
    std::size_t m_freelist_head = 0;

    std::priority_queue<TimedEventData,
                        std::vector<TimedEventData>,
                        CompareByFireTime>
        m_events;

    double m_absolute_time = 0.;
};
