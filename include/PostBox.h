#pragma once

#include "PostBoxI.h"

class PostOffice;

template <class MessageData>
class PostBox : public PostBoxI
{
public:
    PostBox(PostOffice &post_office,
            std::function<void(const MessageData &)> on_receival);

    ~PostBox() override;

    PostBox(const PostBox &other);
    PostBox(PostBox &&other);

private:
    PostOffice *p_post_office;
    std::function<void(const MessageData &)> on_receival;
};

#include "PostBox.inl"