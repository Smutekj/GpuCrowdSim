#ifndef HALF_FLOAT_F
#define HALF_FLOAT_F

struct UnpackedValue
{
    float current_value;
    float max_value;
};

#define FIXED_FLOAT_MAX_VALUE 10000.
#define HALF_FLOAT_BITS_COUNT 16;
#define HALF_FLOAT_BITS_OFFSET1 16;

UnpackedValue unpack(uint datum)
{
    UnpackedValue value;    
    uint current_value_int = bitfieldExtract(datum, 0, HALF_FLOAT_BITS_COUNT);
    uint max_value_int = bitfieldExtract(datum, HALF_FLOAT_BITS_OFFSET1, HALF_FLOAT_BITS_COUNT);
    value.current_value = float(current_value_int) / FIXED_FLOAT_MAX_VALUE;
    value.max_value = float(max_value_int) / FIXED_FLOAT_MAX_VALUE;
    return value
}

uint pack(UnpackedValue value)
{
    uint current_value_int = uint(value.current_value * FIXED_FLOAT_MAX_VALUE);
    uint max_value_int = uint(value.max_value * FIXED_FLOAT_MAX_VALUE);
    return current_value_int + (max_value_int << HALF_FLOAT_BITS_OFFSET1);
}

#endif //HALF_FLOAT_F