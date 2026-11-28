#pragma once
#include "Arduino.h"
#include "WiFiClient.h"
#include <string>
#include <memory>

#define HTTPC_DISABLE_FOLLOW_REDIRECTS 0
#define HTTPC_STRICT_FOLLOW_REDIRECTS 1
#define HTTP_CODE_MOVED_PERMANENTLY 301
#define HTTP_CODE_FOUND 302
#define HTTP_CODE_TEMPORARY_REDIRECT 307
#define HTTP_CODE_PERMANENT_REDIRECT 308
#define HTTP_CODE_OK 200
#define HTTP_CODE_NOT_FOUND 404
#define HTTP_CODE_FORBIDDEN 403

// Stub for ESP32 TLS sslclient_context (used by WeatherModule via forward decl)
struct sslclient_context {};
inline void attach_ssl_certificate_bundle(sslclient_context* ssl_client, bool att) {}

class HTTPClient {
public:
    bool begin(WiFiClient& client, String url) { (void)client; _lastUrl = url.c_str(); return _mockBeginSuccess; }
    bool begin(const String& url) { _lastUrl = url.c_str(); return _mockBeginSuccess; }
    void useHTTP10(bool use) { _lastUseHttp10 = use; }
    void setTimeout(int timeout) { _lastTimeout = timeout; }
    void setFollowRedirects(int follow) { _lastFollowRedirects = follow; }
    void setUserAgent(const char* userAgent) { _lastUserAgent = userAgent ? userAgent : ""; }
    void addHeader(const char* name, const char* value) { (void)name; (void)value; }
    bool connected() { return _mockConnected; }
    int GET() { return _mockGetCode; }
    int POST(const String& payload) { (void)payload; return _mockGetCode; }
    int send(const String& method, const String& body) { (void)method; (void)body; return _mockGetCode; }
    String getLocation() { return String(_mockLocation); }
    int getSize() { return _mockSize; }
    WiFiClient* getStreamPtr() {
        if (_mockStream != nullptr) return _mockStream;
        static WiFiClient c;
        return &c;
    }
    void end() {}

    // Mock configuration and inspection fields for native tests
    bool _mockBeginSuccess = true;
    int _mockGetCode = 200;
    int _mockSize = 0;
    bool _mockConnected = false;
    std::string _mockLocation;
    WiFiClient* _mockStream = nullptr;
    std::string _lastUrl;
    bool _lastUseHttp10 = false;
    int _lastTimeout = 0;
    int _lastFollowRedirects = 0;
    std::string _lastUserAgent;

    // Private member stubs accessed by WeatherModule internal calls
    bool _use_ca_bundle = false;
    std::shared_ptr<sslclient_context> sslclient;
};
