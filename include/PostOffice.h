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

class MessageHolderI
{
public:
    virtual ~MessageHolderI() = default;
    virtual void distribute() = 0;
};

template <class MessageT>
using OnMessageCallback = std::function<void(const MessageT &)>;

template <class MessageType>
class MessageHolder : public MessageHolderI
{

public:
    ~MessageHolder() override = default;

    void send(MessageType message)
    {
        messages.push_back(message);
    }
    
    void sendNow(MessageType message)
    {
        for (auto &call_back : m_subscribers.data())
        {
            call_back(message);
        }
    }

    int subscribe(OnMessageCallback<MessageType> subscriber)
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
            for (const auto &message : messages)
            {
                call_back(message);
            }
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

    utils::DynamicObjectPool2<OnMessageCallback<MessageType>> m_subscribers;
    std::deque<SubscriptionId> m_to_unsubscribe; //!< ids, that will be unsusbcribed after distributing messages
};

class PostOffice
{

public:
    void distributeMessages();

    template <class MessageDataT>
    void send(MessageDataT message);
    
    template <class MessageDataT>
    void sendNow(MessageDataT message);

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
    int subscribeTo(OnMessageCallback<MessageData> &subscriber);

    template <class MessageDataT>
    void unsubscribe(int id);

    template <class MessageDataT>
    void remove(int id);

private:
    std::unordered_map<std::type_index, std::unique_ptr<MessageHolderI>> m_holders;
};

#include "PostOffice.inl"
