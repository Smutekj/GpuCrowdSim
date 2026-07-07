#include "Network.h"

//#include <curl/curl.h>
#include <SDL_net.h>

#include "Utils/Logging.h"
#include "nlohmann/json.hpp"

namespace network
{
    static constexpr const char GAME_UUID[] = "gam_e2475c7b-2eb2-4294-b420-0d1077bd5003";
    static constexpr const char LEADR_HOST_NAME[] = "api.leadrcloud.com";
    static constexpr const char PLATFORM[] =
#if defined(ANDROID)
        "android";
#else
        "pc";
#endif

    static IPaddress s_leadr_address;
    TCPsocket socket;
    SDLNet_SocketSet sockets;

//    static CURL *s_curl = nullptr;

    bool initLibCurl()
    {

//        curl_global_init(CURL_GLOBAL_DEFAULT);

//        s_curl = curl_easy_init();
//        if (!s_curl)
//        {
//            LOGE("Failed to init curl\n");
//            return false;
//        }

        return true;
    }

    static size_t write_callback(char *ptr, size_t size, size_t nmemb, void *userdata)
    {
        std::string *response = static_cast<std::string *>(userdata);
        response->append(ptr, size * nmemb);
        return size * nmemb;
    }

    struct WriteThis
    {
        const char *readptr;
        int sizeleft;
    };
    static size_t read_callback(void *ptr, size_t size, size_t nmemb, void *userp)
    {
        struct WriteThis *pooh = (struct WriteThis *)userp;

        if (size * nmemb > pooh->sizeleft)
        {
            *(char *)ptr = pooh->readptr[0]; /* copy one single byte */
            pooh->readptr++;                 /* advance pointer */
            pooh->sizeleft--;                /* less data left */
            return 1;                        /* we return 1 byte at a time! */
        }

        return 0; /* no more data left to deliver */
    }

    void sendRequest(const char *message)
    {

//        std::string response;
//
//        std::string request;
//
//        WriteThis pooh;
//        pooh.readptr = message;
//        pooh.sizeleft = strlen(message);
//
//        curl_easy_setopt(s_curl, CURLOPT_URL, "https://api.leadrcloud.com/v1/client/sessions");
//        curl_easy_setopt(s_curl, CURLOPT_POST, 1L);
//        curl_easy_setopt(s_curl, CURLOPT_READFUNCTION, read_callback);
//        curl_easy_setopt(s_curl, CURLOPT_READDATA, &pooh);
//        curl_easy_setopt(s_curl, CURLOPT_VERBOSE, 1L);
//
//        // Follow redirects (optional but common)
//        curl_easy_setopt(s_curl, CURLOPT_FOLLOWLOCATION, 1L);
//
//        // TLS verification - keep these ON in production
//        curl_easy_setopt(s_curl, CURLOPT_SSL_VERIFYPEER, 1L);
//        curl_easy_setopt(s_curl, CURLOPT_SSL_VERIFYHOST, 2L);
//
//        // Timeout so it doesn't hang forever
//        curl_easy_setopt(s_curl, CURLOPT_TIMEOUT, 10L);
//
//        CURLcode res = curl_easy_perform(s_curl);
//
//        if (res != CURLE_OK)
//        {
//            LOGI("Request failed: %s", curl_easy_strerror(res));
//        }
//        else
//        {
//            long http_code = 0;
//            curl_easy_getinfo(s_curl, CURLINFO_RESPONSE_CODE, &http_code);
//            LOGI("HTTP %ld", http_code);
//            LOGI("%s", response.c_str());
//        }
    }

    bool init()
    {
        if (!initLibCurl())
        {
            return false;
        }

        int status = SDLNet_Init();
        if (status == -1)
        {
            LOGE("Failed to init SDLNet.\nError: %s", SDLNet_GetError());
            return false;
        }

        status = SDLNet_ResolveHost(&s_leadr_address, LEADR_HOST_NAME, 443);
        LOGI("Address resolution status: %d", status);
        LOGI("IP address: %d", s_leadr_address.host);
        socket = SDLNet_TCP_Open(&s_leadr_address);
        sockets = SDLNet_AllocSocketSet(1);

        std::string send_data = "";

        send_data.append("POST /v1/client/sessions HTTP/1.1\r\n");
        // send_data.append("Host: " + std::string{LEADR_HOST_NAME} + "\r\n");
        send_data.append("Content-Type: application/json\r\n");

        nlohmann::json authentication_content;
        authentication_content["game_id"] = std::string{GAME_UUID};
        authentication_content["client_fingerprint"] = "justTestingToSeeWhatItwillDo";
        authentication_content["platform"] = std::string{PLATFORM};
        nlohmann::json meta_data;
        meta_data["os"] = "Linux";
        meta_data["version"] = "22.04";
        authentication_content["metadata"] = meta_data;

        send_data.append("Content-Length: ");
        send_data.append(std::to_string(authentication_content.dump().size()));
        send_data.append("\r\n");
        send_data.append("\r\n");
        send_data.append("");
        send_data.append(std::string{authentication_content.dump()});

        sendRequest(send_data.c_str());

        return true;
    }

    void deinit()
    {
        SDLNet_Quit();

//        curl_easy_cleanup(s_curl);
//        curl_global_cleanup();
    }

} //! namespace network