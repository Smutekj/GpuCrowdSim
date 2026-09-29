#ifndef BUFFER_MACROS_H
#define BUFFER_MACROS_H

#define ARRAY_BUFFER(name, Type, binding_point, specifiers)                       \
layout(std430, binding = binding_point) specifiers buffer Type##Array             \
{                                                                                 \
    uint name##s_freelist_head;                                                   \
    uint name##s_count;                                                           \
    uint name##s_max_count;                                                       \
    Type name##s[];                                                               \
};                                                                                \

#define ALIVE_IN_BUFFER(name, Type, binding_point, specifiers)                          \
layout(std430, binding = binding_point) specifiers buffer Type##AliveIn                 \
{                                                                                       \
    uint name##s_alive_in_count;                                                        \
    uint name##s_alive_in[];                                                            \
};

#define ALIVE_OUT_BUFFER(name, Type, binding_point, specifiers)                          \
layout(std430, binding = binding_point) specifiers buffer Type##AliveOut                 \
{                                                                                        \
    uint name##s_alive_out_count;                                                        \
    uint name##s_alive_out[];                                                            \
};

#define NEW_BUFFER(name, Type, binding_point, specifiers)                           \
layout(std430, binding = binding_point) specifiers buffer New##Type##s              \
{                                                                                   \
    uint new##name##s_count;                                                        \
    Type new##name##s[];                                                            \
};

#endif // BUFFER_MACROS_H
