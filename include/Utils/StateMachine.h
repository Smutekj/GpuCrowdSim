#pragma once

#include <unordered_map>


namespace utils{



template <typename E>
constexpr typename std::underlying_type<E>::type to_underlying(E e)
{
    return static_cast<typename std::underlying_type<E>::type>(e);
}

template <class State>
class SimpleStateMachine
{
public:
    using TransitionCallback = std::function<void(State)>;

public:
    SimpleStateMachine(State init_state) : m_state(init_state) {}
    void onTransitionTo(State to, TransitionCallback callback)
    {
        m_transitions[to] = callback;
    }

    State getState() const
    {
        return m_state;
    }

    void changeState(State new_state)
    {
        if (m_transitions.contains(new_state))
        {
            m_transitions.at(new_state)(m_state);
        }
        m_state = new_state;
    }

private:
    std::unordered_map<State, TransitionCallback> m_transitions;
    State m_state;
};

} //! namespace utils