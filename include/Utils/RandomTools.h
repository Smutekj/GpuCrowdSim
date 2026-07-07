#pragma once

#include <iterator>
#include <deque>
#include <vector>
#include <random>

#include <Utils/Vector2.h>

namespace utils
{
    void seed(uint32_t seed_value);

    float randfNorm(float mean, float sig);
    float randf(float min = 0, float max = 1);
    int randi(int min, int max);
    int randi(int max);
    
    int poisson(float mean);

    utils::Vector2f randomPosInBox(const utils::Vector2f &ul_corner, const utils::Vector2f &box_size);
    std::vector<int> randomIndexPermutation(std::size_t count);

    template <std::input_or_output_iterator Iter>
    auto randomValue(Iter begin,
                     Iter end)
    {
        std::size_t size = std::distance(end, begin);
        return *(begin + randi(0, size));
    }

    template <class T>
    inline auto randomValue(T &&values)
    {
        return values.at(randi(0, values.size() - 1));
    }

    template <typename T>
    concept ArrayLike =
        requires(T a, std::size_t i) {
            typename T::value_type;
            { a.size() } -> std::convertible_to<std::size_t>;
            { a.at(i) } -> std::same_as<typename T::value_type &>;
        };

    template <ArrayLike Container>
    void permute(Container &data)
    {
        std::size_t n = data.size();
        for (std::size_t i = 0; i < n; ++i)
        {
            std::size_t rand_i = randi(i, n - 1);
            std::swap(data.at(i), data.at(rand_i));
        }
    }

    template <template <class DataType> class Container, class DataType>
    Container<DataType> generatePermutation(const Container<DataType> &data)
    {
        DataType result = data;
        permute(result);
        return result;
    };

    class Random
    {
    public:
        Random()
            : rng(std::random_device{}())
        {
        }

        Random(int seed)
            : rng(seed)
        {
        }

        int getInt(int min, int max)
        {
            std::uniform_int_distribution<std::mt19937::result_type> dist(min, max); // distribution in range [1, 6]
            return dist(rng);
        }

    private:
        std::mt19937 rng;
    };

} //! namespace utils