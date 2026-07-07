
#include "serializers.h"

#include <iostream>
#include <cctype>

#include "PlayerShip.h"
#include "ObjectRegistry.h"

//! THESE MACROS Create a enum with all registered Types and connects it to types themselves!!
/*------------------- */
template <typename T>
constexpr TypeId getTypeId()
{
    return TypeId::GameObject;
}
template <typename T>
constexpr int getTypeIndex()
{
    return 0;
}
#define MAKE_ID(type)                                           \
    template <>                                                 \
    constexpr TypeId getTypeId<type>() { return TypeId::type; } \
    template <>                                                 \
    constexpr int getTypeIndex<type>() { return static_cast<int>(TypeId::type); }
OBJ_LIST(MAKE_ID)
#undef MAKE_ID

using SerializerFunc = nlohmann::json (*)(const GameObjectSpec &);
using DeserializerFunc = std::shared_ptr<GameObjectSpec> (*)(const nlohmann::json &, int, int);

static std::array<SerializerFunc, (std::size_t)TypeId::Count> s_spec_serializers;
static std::array<DeserializerFunc, (std::size_t)TypeId::Count> s_spec_deserializers;

nlohmann::json serializeSpec(GameObjectSpec &spec)
{
    std::size_t serializer_id = static_cast<std::size_t>(spec.obj_type);
    if (!s_spec_serializers.at(serializer_id))
    {
        std::cout << "Serializer for spec not registered!" << std::endl;
        return {};
    }
    return s_spec_serializers.at(serializer_id)(spec);
}

std::shared_ptr<GameObjectSpec> deserializeSpec(TypeId type_id, const nlohmann::json &json, int level, int max_level)
{
    auto deserializer_id = static_cast<std::size_t>(type_id);
    if (!s_spec_deserializers.at(deserializer_id))
    {
        std::cout << "Deserializer for spec not registered!" << std::endl;
        return nullptr;
    }
    return s_spec_deserializers.at(deserializer_id)(json, level, max_level);
}

template <class EntityType, class SpecType>
static std::shared_ptr<GameObjectSpec> leveledDeserializer(
    const nlohmann::json &data,
    int level,
    int max_level)
{
    auto spec = deserialize<SpecType>(data, level, max_level);
    spec.obj_type = getTypeId<EntityType>();
    return std::make_shared<SpecType>(spec);
}

template <class EntityType>
void registerSpecSerializer()
{
    using SpecType = EntityType::Spec;
    if constexpr (boost::describe::has_describe_members<SpecType>::value)
    {
        auto func_id = static_cast<std::size_t>(getTypeId<EntityType>());

        s_spec_serializers.at(func_id) = [](const GameObjectSpec &spec)
        {
            return serialize(static_cast<const SpecType &>(spec));
        };

        s_spec_deserializers.at(func_id) = [](const nlohmann::json &data, int level, int max_level)
        {
            auto spec = deserialize<SpecType>(data, level, max_level);
            spec.obj_type = getTypeId<EntityType>();
            return std::static_pointer_cast<GameObjectSpec>(std::make_shared<SpecType>(spec));
        };
    }
};

template <class... EntityTypes>
void registerTheSerializers()
{
    (registerSpecSerializer<EntityTypes>(), ...);
}

void registerSerializers()
{
    registerTheSerializers<TYPE_LIST>();
}

float decodeValue(const std::string &code, std::size_t level, std::size_t max_level)
{
    std::size_t params_start = code.find('(');
    std::size_t params_end = code.find(')');

    assert(params_start != std::string::npos && params_end != std::string::npos);
    auto is_number = [](char c)
    { return (c >= '0' && c <= '9') || c == '.' || c == '-'; };

    std::size_t param_count = 1 + std::count_if(begin(code) + params_start, end(code), [](char c)
                                                { return c == ','; });
    std::vector<float> params(param_count);
    for (std::size_t param_id = 0; param_id < param_count; ++param_id)
    {
        params_start = std::find_if(begin(code) + params_start, end(code), is_number) - begin(code);
        params_end = std::find_if_not(begin(code) + params_start, end(code), is_number) - begin(code);

        params[param_id] = std::stof(std::string{code.begin() + params_start, code.begin() + params_end});

        params_start = code.find(',', params_end);
    }

    std::size_t func_name_start = std::find_if(begin(code), end(code), [](char c)
                                               { return std::isalpha(c); }) -
                                  begin(code);
    auto function_name = std::string_view{code.begin() + func_name_start, code.begin() + code.find('(')};
    if (function_name == "lerp")
    {
        assert(param_count == 2);
        return std::lerp(params[0], params[1], level / float(max_level));
    }
    else if (function_name == "lerpClamp")
    {
        assert(param_count == 2 || param_count == 4);
        if (param_count == 2)
        {
            return std::lerp(params[0], params[1], std::clamp(level / (float)max_level, 0.f, 1.f));
        }
        else if (param_count == 4)
        {
            float min = params[0];
            float max = params[1];
            float min_level_threshold = params[2];
            float max_level_threshold = params[3];
            float level_fraction = (level - min_level_threshold)/ (max_level_threshold - min_level_threshold);
            level_fraction = std::clamp(level_fraction, 0.f, 1.f);
            return std::lerp(min, max, level_fraction);
        }
    }
    // std::size_t first_param_start = std::find_if(begin(code) + params_start, end(code), is_number) - begin(code);
    // std::size_t first_param_end = std::find_if_not(begin(code) + first_param_start, end(code), is_number) - begin(code);
    // std::size_t comma_pos = code.find(',', first_param_end);

    // std::size_t second_param_start = std::find_if(begin(code) + comma_pos, end(code), is_number) -
    //                                  begin(code);
    // std::size_t second_param_end = std::find_if_not(begin(code) + second_param_start, end(code), is_number) -
    //                                begin(code);

    // float first_param = std::stof(std::string{code.begin() + first_param_start, code.begin() + first_param_end});
    // float second_param = std::stof(std::string{code.begin() + second_param_start, code.begin() + second_param_end});

    return 0.f;
}

int getValue(const nlohmann::json &data, const char *key, int default_value, int level, int max_level)
{
    return data.value(key, default_value);
}

float getValue(const nlohmann::json &data, const char *key, float default_value, int level, int max_level)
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
    return decodeValue(data.at(key), level, max_level);
}