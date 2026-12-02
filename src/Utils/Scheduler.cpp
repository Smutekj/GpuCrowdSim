#include "Scheduler.h"

#include <cassert>

TimedEventBuilder::TimedEventBuilder(Scheduler &timers, std::size_t event_id)
    : root_event_id(event_id),
      event_id(event_id),
      m_timers(timers)
{
}

std::size_t TimedEventBuilder::finally(std::function<void()> callback, float period, float delay, int repeat_count)
{
    std::size_t last_event_id =
        m_timers.createEvent(
            [callback](float, int)
            {
                callback();
                return true;
            },
            period, delay, repeat_count);

    m_timers.m_event_pool[last_event_id].head_id = root_event_id;
    m_timers.m_event_pool[event_id].p_next = last_event_id;

    return root_event_id;
}

TimedEventBuilder TimedEventBuilder::then(
    std::function<bool(float, int)> callback,
    float period,
    float delay,
    int repeat_count)
{
    std::size_t next_event_id = m_timers.createEvent(callback, period, delay, repeat_count);

    m_timers.m_event_pool.at(next_event_id).head_id = root_event_id;
    m_timers.m_event_pool.at(event_id).p_next = next_event_id;

    event_id = next_event_id;
    return *this;
}

std::size_t Scheduler::createEvent(
    std::function<bool(float, int)> callback,
    float period,
    float delay,
    int repeat_count)
{
    std::size_t event_id = m_freelist_head;
    if (m_event_count == m_max_event_count)
    {
        m_max_event_count++;
        m_freelist_head = m_max_event_count;
    }
    else
    {
        m_freelist_head = m_event_pool[m_freelist_head].p_next;
    }
    m_event_count++;
    assert(m_event_count < m_event_pool.size());
    assert(event_id < m_max_event_count);

    m_event_pool[event_id] =
        TimedEvent{
            .callback = callback,
            .period = period,
            .delay = delay,
            .max_repeats_count = repeat_count,
            .head_id = event_id};

    return event_id;
}

TimedEventBuilder Scheduler::addEvent(
    std::function<bool(float, int)> callback,
    float period,
    float delay,
    int repeat_count)
{
    std::size_t event_id = createEvent(callback, period, delay, repeat_count);

    m_events.push({.id = event_id, .fire_time = m_absolute_time + delay});

    return TimedEventBuilder{*this, event_id};
}

TimedEventBuilder Scheduler::runDelayed(
    std::function<void()> callback,
    float delay)
{
    auto event = [callback](float, int)
    {
        callback();
        return true;
    };
    std::size_t event_id = createEvent(event, delay, delay, 1);

    m_events.push({.id = event_id, .fire_time = m_absolute_time + delay});

    return TimedEventBuilder{*this, event_id};
}

std::size_t TimedEventBuilder::getId() const
{
    return event_id;
}

std::size_t Scheduler::addInfiniteEvent(
    std::function<bool(float, int)> callback,
    float period,
    float delay)
{
    std::size_t event_id = createEvent(callback, period, delay, -1);

    m_events.push({.id = event_id, .fire_time = m_absolute_time + delay});

    return event_id;
}

void Scheduler::cancelEvent(TimedEventId event_id)
{
    if (m_event_count == 0)
    {
        return;
    }

    //! cancel the entire list of events
    int id = event_id;
    while (id != -1)
    {
        m_event_pool[id].canceled = true;
        id = m_event_pool[id].p_next;
    }
}

void Scheduler::update(float dt)
{
    m_absolute_time += dt;
    //! we remember
    std::deque<TimedEventData> to_add;
    std::deque<TimedEventId> to_free;

    while (!m_events.empty() && m_events.top().fire_time < m_absolute_time)
    {
        double fire_time = m_events.top().fire_time;
        std::size_t event_id = m_events.top().id;
        m_events.pop();

        TimedEvent &event = m_event_pool[event_id];
        if (event.canceled)
        {
            //! return to pool
            to_free.push_back(event_id);
            continue;
        }
        if(event.paused)
        {
            m_events.push(TimedEventData{
                .id = event_id,
                .fire_time = fire_time + event.period
            });
            continue;
        }

        if (!event.callback(m_absolute_time - fire_time, event.repeats_count))
        {
            //! event canceled itself --> force next event in chain
            event.max_repeats_count = 1;
            event.repeats_count = event.max_repeats_count;
        }
        event.repeats_count++;

        if (event.max_repeats_count <= 0 || event.repeats_count < event.max_repeats_count)
        {
            //! will repeat the event if inifinite or if counter not exhausted
            to_add.push_back({.id = event_id, .fire_time = fire_time + event.period});
        }
        else
        {
            //! last repetition fired
            if (m_event_pool[event_id].p_next != -1)
            {
                // schedule next event
                std::size_t next_event_id = m_event_pool[event_id].p_next;
                TimedEvent &next_event = m_event_pool.at(next_event_id);
                m_events.push({.id = next_event_id, .fire_time = fire_time + next_event.delay});
            }
            else
            {
                // no other event scheduled -> return id to pool
                to_free.push_back(event_id);
            }
        }
    }

    for (TimedEventData &data : to_add)
    {
        m_events.push(data);
    }
    for (TimedEventId freed_id : to_free)
    {
        freeEvent(freed_id);
    }
}

void Scheduler::freeEvent(TimedEventId event_id)
{
    if (m_event_count == 0)
    {
        return;
    }
    std::size_t root_event = m_event_pool[event_id].head_id;

    int id = root_event;
    while (id != -1)
    {
        int next_id = m_event_pool[id].p_next;
        m_event_pool[id].p_next = m_freelist_head;
        m_freelist_head = id;
        assert(m_event_count > 0);
        m_event_count--;

        m_event_pool[id].canceled = true;

        id = next_id;
    }
}

void Scheduler::clear()
{
    while (!m_events.empty())
    {
        TimedEventData event = m_events.top();
        freeEvent(event.id);
        m_events.pop();
    }
}

bool Scheduler::isCanceled(TimedEventId id) const
{
    return m_event_pool.at(id).canceled;
}

bool Scheduler::pauseEvent(TimedEventId id)
{
    if(!contains(id))
    {
        return false;
    }
    
    m_event_pool.at(id).paused = true;

    return true;
}

bool Scheduler::resumeEvent(TimedEventId id)
{
    if(!contains(id))
    {
        return false;
    }
    
    m_event_pool.at(id).paused = false;

    return true;
}

bool Scheduler::contains(TimedEventId id) const
{
    return id < m_event_pool.size() && m_event_pool.at(id).head_id != NULL_TIME_EVENT;
}
    