#pragma once

class PostOffice;

class PostBoxI
{
public:
    PostBoxI() = default;
    virtual ~PostBoxI() = default;

protected:
    int id = -1;
};

template <class MessageData>
class PostBox : public PostBoxI
{
public:
    PostBox(PostOffice &post_office,
            std::function<void(const std::deque<MessageData> &)> on_receival);

    ~PostBox() override;

    PostBox(const PostBox &other);
    PostBox(PostBox &&other);

private:
    PostOffice *p_post_office;
    std::function<void(const std::deque<MessageData> &)> on_receival;
};

#include "PostBox.inl"