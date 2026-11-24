#ifndef BUFFER_MACROS_H
#define BUFFER_MACROS_H

#define MAKE_ARRAY_BUFFER(name, Type, binding_point, specifiers)                       \
layout(std430, binding = binding_point) specifiers buffer Type##Array             \
{                                                                                 \
    uint name##s_freelist_head;                                                   \
    uint name##s_count;                                                           \
    uint name##s_max_count;                                                       \
    uint name##s_padding1;                                                       \
    Type name##s[];                                                               \
};                           

#define MAKE_ALIVE_IDS_IN_BUFFER(name, Type, binding_point, specifiers)                          \
layout(std430, binding = binding_point) specifiers buffer Type##AliveIn                 \
{                                                                                       \
    uint name##s_alive_in_count;                                                        \
    uint name##s_alive_in[];                                                            \
};

#define MAKE_ALIVE_IDS_OUT_BUFFER(name, Type, binding_point, specifiers)                          \
layout(std430, binding = binding_point) specifiers buffer Type##AliveOut                 \
{                                                                                        \
    uint name##s_alive_out_count;                                                        \
    uint name##s_alive_out[];                                                            \
};

#define MAKE_FREE_IDS_BUFFER(name, Type, binding_point, specifiers)                          \
layout(std430, binding = binding_point) specifiers buffer Type##Free                 \
{                                                                                       \
    uint name##s_free_count;                                                        \
    uint name##s_free[];                                                            \
};

#define MAKE_ALIVE_IN_BUFFER(name, Type, binding_point, specifiers)                          \
layout(std430, binding = binding_point) specifiers buffer Type##AliveIn                 \
{                                                                                       \
    uint name##s_alive_in_count;                                                        \
    uint name##s_alive_in_padding1;                                                        \
    uint name##s_alive_in_padding2;                                                        \
    uint name##s_alive_in_padding3;                                                        \
    Type name##s_alive_in[];                                                            \
};

#define MAKE_ALIVE_OUT_BUFFER(name, Type, binding_point, specifiers)                          \
layout(std430, binding = binding_point) specifiers buffer Type##AliveOut                 \
{                                                                                       \
    uint name##s_alive_out_count;                                                        \
    uint name##s_alive_out_padding1;                                                        \
    uint name##s_alive_out_padding2;                                                        \
    uint name##s_alive_out_padding3;                                                        \
    Type name##s_alive_out[];                                                            \
};


#define MAKE_NEW_OBJECTS_BUFFER(name, Type, binding_point, specifiers)              \
layout(std430, binding = binding_point) specifiers buffer New##Type##s              \
{                                                                                   \
    uint new_##name##s_count;                                                        \
    uint new_##name##s_padding1;                                                     \
    uint new_##name##s_padding2;                                                     \
    uint new_##name##s_padding3;                                                     \
    Type new_##name##s[];                                                            \
};

#endif // BUFFER_MACROS_H
