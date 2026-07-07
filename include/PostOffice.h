#pragma once

#include <queue>
#include <unordered_map>
#include <tuple>
#include <memory>
#include <functional>
#include <typeindex>

#include "GameEvents.h"
#include "GameObject.h"
#include "Utils/ContiguousColony.h"

using SubscriptionId = int;

template <class MessageT>
using Callback = std::function<void(const std::deque<MessageT> &)>;

class MessageHolderI
{
public:
    virtual ~MessageHolderI() = default;
    virtual void distribute() = 0;
};

template <class MessageType>
class MessageHolder : public MessageHolderI
{
public:
    ~MessageHolder() override = default;

    void sendNow(MessageType message)
    {
        assert(false); //! TODO will implement
    }
    void send(MessageType message)
    {
        messages.push_back(message);
    }

    int subscribe(Callback<MessageType> subscriber)
    {
        int new_id = m_subscribers.insert(subscriber);
        return new_id;
    }

    //!  \brief removes subscriber after distributing all messages
    void unsubscribe(SubscriptionId id)
    {
        m_to_unsubscribe.push_back(id);
    }
    //!  \brief removes subscriber immediately
    //! \warning DO NOT USE INSIDE EVENT CALLBACKS!!!
    void remove(int id)
    {
        m_subscribers.remove(id);
    }

    virtual void distribute() override
    {
        for (auto &call_back : m_subscribers.data())
        {
            call_back(messages);
        }
        messages.clear();

        for (SubscriptionId id : m_to_unsubscribe)
        {
            m_subscribers.remove(id);
        }
        m_to_unsubscribe.clear();
    };

private:
    std::deque<MessageType> messages;

    utils::DynamicObjectPool2<Callback<MessageType>> m_subscribers;
    std::deque<SubscriptionId> m_to_unsubscribe; //!< ids, that will be unsusbcribed after distributing messages
};

struct CollisionEvent
{
    int id_a;
    int id_b;
};

// template <>
// class MessageHolder<CollisionEvent> : public MessageHolderI
// {

// public:
//     virtual void distribute()
//     {
//         for (auto event : messages)
//         {

//         }

//         for (auto [id, call_back] : type_type_subscribers)
//         {
//             call_back(messages);
//         }
//         messages.clear();
//     };

// private:
//     int next_id = 0;
//     SubscribersT<CollisionEvent> id_id_subscribers;
//     SubscribersT<CollisionEvent> id_type_subscribers;
//     SubscribersT<CollisionEvent> type_type_subscribers;

//     std::deque<CollisionEvent> messages;
// };

class PostOffice
{

public:
    ~PostOffice() {}

    void distributeMessages();

    template <class MessageDataT>
    void send(MessageDataT message);

    template <class MessageDataT>
    void registerEvent();

    template <class... MessageData>
    void registerEvents();

private:
    template <class MessageData>
    friend class PostBox;

    template <class MessageData>
    bool isRegistered() const;

    template <class MessageData>
    MessageHolder<MessageData> &getHolder();

    template <class MessageData>
    int subscribeTo(Callback<MessageData> &subscriber);

    template <class MessageDataT>
    void unsubscribe(int id);

    template <class MessageDataT>
    void remove(int id);

    std::unordered_map<std::type_index, std::unique_ptr<MessageHolderI>> m_holders;
};

#include "PostOffice.inl"
