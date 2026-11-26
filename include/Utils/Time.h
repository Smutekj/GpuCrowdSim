#pragma once

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#else
#include <chrono>
namespace chr = std::chrono;
#endif

namespace utils
{

    inline auto timeNow()
    {
#if defined(__EMSCRIPTEN__)
        return emscripten_get_now();
#else
        return chr::steady_clock::now();
#endif
    }

    using TimeType = decltype(timeNow());
    //! returns time interval in milliseconds
    double getDt(TimeType end, TimeType begin);

    template <class Callback>
    struct TimeBlockCpu
    {
        TimeBlockCpu(Callback on_report)
            : m_on_report(on_report)
        {
            m_start_tic = utils::timeNow();
        }

        ~TimeBlockCpu()
        {
            m_on_report(utils::getDt(utils::timeNow(), m_start_tic));
        }

    private:
        TimeType m_start_tic;
        Callback m_on_report;
    };

} //! namespace utils