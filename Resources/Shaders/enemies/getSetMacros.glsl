#ifndef GET_SET_MACROS_H
#define GET_SET_MACROS_H


#define MAKE_GETSET_UINT(Type, Name, value_name, bit_offset, bit_count) \
void set##Name(inout Type entry, uint new_value)                       \
{                                                                            \
    entry.value_name = bitfieldInsert(entry.value_name, new_value, bit_offset, bit_count); \
} \
uint get##Name(in Type entry) \
{ \
    return bitfieldExtract(entry.value_name, bit_offset, bit_count); \
}

#define MAKE_GETSET(Type, Name, value_name, bit_offset, bit_count, scale) \
void set##Name(inout Type entry, float new_value)                       \
{                                                                            \
    float normalized_value = clamp(new_value/scale, 0., 1.);        \
    uint encoded_value = uint(round(normalized_value* float((1 << (bit_count) - 1)))); \
    entry.value_name = bitfieldInsert(entry.value_name, encoded_value, bit_offset, bit_count); \
} \
float get##Name(in Type entry) \
{ \
    uint encoded_value = bitfieldExtract(entry.value_name, bit_offset, bit_count); \
    float value = float(encoded_value)  / float((1 << (bit_count)) - 1); \
    return value * scale; \
} 

#define MAKE_GETSET2(Type, Name, field, bit_offset, bit_count, low, high)                      \
void set##Name(inout Type entry, float new_value)                                          \
{                                                                                          \
    const float max_value = float((1u << (bit_count)) - 1u);                                  \
    float normalized_value = clamp((new_value - (low)) / ((high) - (low)), 0.0, 1.0);         \
    uint encoded_value = uint(round(normalized_value * max_value));                            \
    entry.field = bitfieldInsert(entry.field, encoded_value, (bit_offset), (bit_count));        \
}                                                                                          \
float get##Name(in Type entry)                                                             \
{                                                                                          \
    const float max_value = float((1u << (bit_count)) - 1u);                                  \
    uint encoded_value = bitfieldExtract(entry.field, (bit_offset), (bit_count));                    \
    return (low) + float(encoded_value) * (((high) - (low)) / max_value);                                   \
}

#endif //GET_SET_MACROS_H