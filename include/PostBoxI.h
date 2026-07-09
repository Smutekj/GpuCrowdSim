#pragma once

class PostBoxI
{
public:
    PostBoxI() = default;
    virtual ~PostBoxI() = default;

protected:
    int id = -1;
};
