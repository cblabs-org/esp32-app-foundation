#pragma once
#include <cstdint>
#include <string>
#include <tuple>
#include <vector>
#include <functional>
#include "Arduino.h"
#include "esp_system.h"
#include "freertos/task.h"

// Define ESP-IDF error types for native build
typedef int esp_err_t;
#ifndef ESP_OK
#define ESP_OK 0
#endif
#ifndef ESP_FAIL
#define ESP_FAIL -1
#endif
#ifndef ESP_ERR_INVALID_STATE
#define ESP_ERR_INVALID_STATE 0x103
#endif

typedef void* httpd_handle_t;

typedef struct httpd_config {
    size_t   stack_size          = 4096;
    uint16_t max_open_sockets    = 7;
    uint16_t max_uri_handlers    = 8;
    bool     lru_purge_enable    = false;
    bool     keep_alive_enable   = false;
    int      keep_alive_idle     = 0;
    int      keep_alive_interval = 0;
    int      keep_alive_count    = 0;
    unsigned task_priority       = 5;
    int      core_id             = tskNO_AFFINITY;
} httpd_config_t;

typedef struct httpd_ssl_config {
    httpd_config_t httpd{};
} httpd_ssl_config_t;

struct StubHttpdLruState {
    int            callCount = 0;
    httpd_handle_t lastHandle = nullptr;
    int            lastSockfd = -1;
    esp_err_t      returnValue = ESP_OK;
};

inline StubHttpdLruState& stub_httpd_lru_state() {
    static StubHttpdLruState s_state;
    return s_state;
}

inline void stub_reset_httpd_lru_state() {
    stub_httpd_lru_state() = StubHttpdLruState{};
}

inline esp_err_t httpd_sess_update_lru_counter(httpd_handle_t handle, int sockfd) {
    auto& st = stub_httpd_lru_state();
    st.callCount++;
    st.lastHandle = handle;
    st.lastSockfd = sockfd;
    return st.returnValue;
}

#define HTTP_GET     0b00000001
#define HTTP_POST    0b00000010
#define HTTP_DELETE  0b00000100
#define HTTP_PUT     0b00001000
#define HTTP_PATCH   0b00010000
#define HTTP_HEAD    0b00100000
#define HTTP_OPTIONS 0b01000000
#define HTTP_ANY     0b01111111

class PsychicResponse {
public:
    std::vector<std::tuple<int, std::string, std::string>> sentResponses;
    std::vector<std::pair<std::string, std::string>> headers;

    virtual esp_err_t send(int code, const char* contentType, const char* content) {
        sentResponses.emplace_back(code, contentType ? contentType : "", content ? content : "");
        return ESP_OK;
    }
    virtual esp_err_t send(int code, const char* contentType, const uint8_t* content, size_t len) {
        sentResponses.emplace_back(
            code,
            contentType ? contentType : "",
            (content && len > 0) ? std::string(reinterpret_cast<const char*>(content), len) : "");
        return ESP_OK;
    }
    virtual esp_err_t send(int code, const char* contentType, const char* content, size_t len) {
        sentResponses.emplace_back(
            code,
            contentType ? contentType : "",
            (content && len > 0) ? std::string(content, len) : "");
        return ESP_OK;
    }
    virtual esp_err_t send(const char* content) {
        sentResponses.emplace_back(200, "text/plain", content ? content : "");
        return ESP_OK;
    }
    virtual esp_err_t send(const String& content) {
        sentResponses.emplace_back(200, "text/plain", content.c_str());
        return ESP_OK;
    }
    virtual esp_err_t send() {
        sentResponses.emplace_back(_pendingCode, _pendingContentType, _pendingContent);
        return ESP_OK;
    }
    virtual void setContent(const uint8_t* content, size_t len) {
        _pendingContent = (content && len > 0)
            ? std::string(reinterpret_cast<const char*>(content), len)
            : std::string();
    }
    virtual void setContentType(const char* type) { _pendingContentType = type ? type : ""; }
    virtual void setCode(int code) { _pendingCode = code; }
    virtual void addHeader(const char* name, const char* value) {
        if (name) {
            headers.emplace_back(name, value ? value : "");
        }
    }
    virtual esp_err_t redirect(const char* url) { (void)url; return ESP_OK; }

private:
    int _pendingCode = 200;
    std::string _pendingContentType;
    std::string _pendingContent;
};

class PsychicWebParameter {
public:
    String value() { return ""; }
};

class PsychicRequest {
public:
    virtual String host() { return String(""); }
    virtual String url() { return String(""); }
    virtual String uri() { return String(""); }
    virtual String header(const char* name) { return String(""); }
    virtual bool hasHeader(const char* name) { return false; }
    virtual std::string body() { return std::string(); }
    virtual size_t contentLength() { return 0; }
    virtual const char* bodyCStr() { return ""; }
    virtual int method() { return HTTP_GET; }
    virtual bool hasParam(const char* name) { return false; }
    virtual PsychicWebParameter* getParam(const char* name) { static PsychicWebParameter p; return &p; }
};

typedef std::function<esp_err_t(PsychicRequest *request, PsychicResponse *response)> PsychicHttpRequestCallback;
typedef std::function<esp_err_t()> PsychicMiddlewareNext;
typedef std::function<esp_err_t(PsychicRequest*, PsychicResponse*, PsychicMiddlewareNext)> PsychicMiddlewareCallback;

class PsychicEndpoint {};
class PsychicHandler {
public:
    virtual ~PsychicHandler() = default;
    virtual bool canHandle(PsychicRequest* /*request*/) { return true; }
    virtual esp_err_t handleRequest(PsychicRequest* /*request*/, PsychicResponse* /*response*/) { return ESP_FAIL; }
};

class PsychicHttpServer {
public:
    PsychicHttpServer(uint16_t port = 80) { (void)port; }
    virtual ~PsychicHttpServer() {}
    esp_err_t begin() {
        if (beginResult != ESP_OK) {
            return beginResult;
        }
        server = this;
        _running = true;
        return ESP_OK;
    }
    void end() {
        _running = false;
        server = nullptr;
    }
    bool isRunning() const { return _running; }

    struct Route {
        std::string uri;
        int method;
        PsychicHttpRequestCallback handler;
    };
    struct HandlerRoute {
        std::string uri;
        int method;
        PsychicHandler* handler;
    };
    std::vector<Route> routes;
    std::vector<HandlerRoute> handlerRoutes;
    std::vector<PsychicMiddlewareCallback> middlewares;
    PsychicHttpRequestCallback notFoundHandler;
    httpd_handle_t server = nullptr;
    httpd_config_t config{};
    esp_err_t beginResult = ESP_OK;
    unsigned long maxUploadSize = 2048 * 1024;

    PsychicEndpoint* on(const char* uri, int method, PsychicHttpRequestCallback handler) {
        routes.push_back({uri, method, handler});
        return nullptr;
    }
    PsychicEndpoint* on(const char* uri, int method, PsychicHandler* handler) {
        handlerRoutes.push_back({uri ? uri : "", method, handler});
        return nullptr;
    }
    void onNotFound(PsychicHttpRequestCallback handler) { notFoundHandler = handler; } // Stub for captive portal / TLS redirect
    void addMiddleware(PsychicMiddlewareCallback fn) {
        middlewares.push_back(fn);
    }
    static void setMaxRequestBodySize(uint32_t size) {
        lastMaxBodySize = size;
    }

    static uint32_t lastMaxBodySize;

private:
    bool _running = false;
};

inline uint32_t PsychicHttpServer::lastMaxBodySize = 0;

class PsychicHttpsServer : public PsychicHttpServer {
public:
    PsychicHttpsServer() : PsychicHttpServer(443) {
        // Mirror real PsychicHttpsServer constructor default (2 sockets)
        ssl_config.httpd.max_open_sockets = 2;
        ssl_config.httpd.lru_purge_enable = true;
    }
    httpd_ssl_config_t ssl_config{};
    void setCertificate(const char* cert, const char* private_key) { (void)cert; (void)private_key; }
    void setCertificate(const uint8_t* cert, size_t cert_size, const uint8_t* private_key, size_t private_key_size) {
        (void)cert; (void)cert_size; (void)private_key; (void)private_key_size;
    }
};
