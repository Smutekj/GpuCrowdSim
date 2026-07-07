#include "Network.h"

#include "Utils/Logging.h"
#include "nlohmann/json.hpp"

namespace network
{
    static constexpr const char GAME_UUID[] = "gam_e2475c7b-2eb2-4294-b420-0d1077bd5003";
    static constexpr const char LEADR_HOST_NAME[] = "api.leadrcloud.com";
    static constexpr const char PLATFORM[] = "web";

    bool init()
    {
        return true;
    }
    void deinit()
    {
    }

} //! namespace network