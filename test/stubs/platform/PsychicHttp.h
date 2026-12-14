#pragma once
#include <cstdint>
#include <string>
#include <tuple>
#include <vector>
#include <functional>
#include "Arduino.h"
#include "esp_system.h"

// Define ESP-IDF error types for native build
typedef int esp_err_t;
#ifndef ESP_OK
#define ESP_OK 0
#endif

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
class PsychicHandler {};

class PsychicHttpServer {
public:
    PsychicHttpServer(uint16_t port = 80) {}
    virtual ~PsychicHttpServer() {}
    esp_err_t begin() { return ESP_OK; }
    void end() {}

    struct Route {
        std::string uri;
        int method;
        PsychicHttpRequestCallback handler;
    };
    std::vector<Route> routes;
    std::vector<PsychicMiddlewareCallback> middlewares;
    unsigned long maxUploadSize = 2048 * 1024;

    PsychicEndpoint* on(const char* uri, int method, PsychicHttpRequestCallback handler) {
        routes.push_back({uri, method, handler});
        return nullptr;
    }
    PsychicEndpoint* on(const char* uri, int method, PsychicHandler* handler) {
        (void)uri; (void)method; (void)handler;
        return nullptr;
    }
    void onNotFound(PsychicHttpRequestCallback handler) { (void)handler; } // Stub for captive portal
    void addMiddleware(PsychicMiddlewareCallback fn) {
        middlewares.push_back(fn);
    }
    static void setMaxRequestBodySize(uint32_t size) {
        lastMaxBodySize = size;
    }

    static uint32_t lastMaxBodySize;
};

inline uint32_t PsychicHttpServer::lastMaxBodySize = 0;

class PsychicHttpsServer : public PsychicHttpServer {
public:
    PsychicHttpsServer() : PsychicHttpServer(443) {}
    void setCertificate(const char* cert, const char* private_key) {}
    void setCertificate(const uint8_t* cert, size_t cert_size, const uint8_t* private_key, size_t private_key_size) {}
};
