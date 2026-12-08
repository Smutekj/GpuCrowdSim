
#include "serializers.h"


#include <iostream>
#include <cctype>

float decodeValue(const std::string &code)
{
    // std::size_t params_start = code.find('(');
    // std::size_t params_end = code.find(')');

    // assert(params_start != std::string::npos && params_end != std::string::npos);
    // auto is_number = [](char c)
    // { return (c >= '0' && c <= '9') || c == '.' || c == '-'; };

    // std::size_t param_count = 1 + std::count_if(begin(code) + params_start, end(code), [](char c)
    //                                             { return c == ','; });
    // std::vector<float> params(param_count);
    // for (std::size_t param_id = 0; param_id < param_count; ++param_id)
    // {
    //     params_start = std::find_if(begin(code) + params_start, end(code), is_number) - begin(code);
    //     params_end = std::find_if_not(begin(code) + params_start, end(code), is_number) - begin(code);

    //     params[param_id] = std::stof(std::string{code.begin() + params_start, code.begin() + params_end});

    //     params_start = code.find(',', params_end);
    // }

    // std::size_t func_name_start = std::find_if(begin(code), end(code), [](char c)
    //                                            { return std::isalpha(c); }) -
    //                               begin(code);
    // auto function_name = std::string_view{code.begin() + func_name_start, code.begin() + code.find('(')};
    // if (function_name == "lerp")
    // {
    //     assert(param_count == 2);
    //     return std::lerp(params[0], params[1], level / float(max_level));
    // }
    // else if (function_name == "lerpClamp")
    // {
    //     assert(param_count == 2 || param_count == 4);
    //     if (param_count == 2)
    //     {
    //         return std::lerp(params[0], params[1], std::clamp(level / (float)max_level, 0.f, 1.f));
    //     }
    //     else if (param_count == 4)
    //     {
    //         float min = params[0];
    //         float max = params[1];
    //         float min_level_threshold = params[2];
    //         float max_level_threshold = params[3];
    //         float level_fraction = (level - min_level_threshold)/ (max_level_threshold - min_level_threshold);
    //         level_fraction = std::clamp(level_fraction, 0.f, 1.f);
    //         return std::lerp(min, max, level_fraction);
    //     }
    // }

    return 0.f;
}

int getValue(const nlohmann::json &data, const char *key, int default_value)
{
    return data.value(key, default_value);
}

float getValueF(const nlohmann::json &data, const char *key, float default_value)
{
    if (!data.contains(key))
    {
        return default_value;
    }
    if (data.at(key).is_number())
    {
        return data.at(key);
    }
    if (!data.at(key).is_string())
    {
        return default_value;
    }
    return decodeValue(data.at(key));
}