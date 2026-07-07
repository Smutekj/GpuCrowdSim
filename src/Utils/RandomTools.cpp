#include "RandomTools.h"

namespace utils
{
    static std::random_device s_device;
    static std::minstd_rand0 e2(s_device());

    void seed(uint32_t seed_value)
    {
        e2.seed(seed_value);
    }

    float randfNorm(float mean, float sig)
    {
        std::normal_distribution<float> distribution(mean, sig);
        return distribution(e2);
    }

    float randf(float min, float max)
    {
        std::uniform_real_distribution<float> s_uniform_dist(min, max);
        return s_uniform_dist(e2);
    }

    int poisson(float mean)
    {
        std::poisson_distribution<int> s_dist(mean);
        return s_dist(e2);
    }

    utils::Vector2f randomPosInBox(const utils::Vector2f &ul_corner, const utils::Vector2f &box_size)
    {
        return {ul_corner.x + randf(0, 1) * box_size.x,
                ul_corner.y + randf(0, 1) * box_size.y};
    }

    int randi(int min, int max)
    {
        std::uniform_int_distribution<int> uniform_dist(min, max);
        return uniform_dist(e2);
    }

    int randi(int max)
    {
        return randi(0, max);
    }

    std::vector<int> randomIndexPermutation(std::size_t count)
    {
        std::vector<int> cell_ids(count);
        std::size_t n(0);
        std::generate(std::begin(cell_ids), std::end(cell_ids), [&]
                      { return n++; });
        permute(cell_ids);
        return cell_ids;
    }

};