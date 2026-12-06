#pragma once
#include "Arduino.h"
#include "WiFiClient.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <memory>
#include <utility>
#include <vector>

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
    struct MockHttpResponse {
        int statusCode = 200;
        std::string body;
        std::string location;
        int sizeOverride = -1;
        bool beginSuccess = true;
    };

    using MockHttpResponder = MockHttpResponse (*)(const std::string& url, void* ctx);

    struct MockRegistryState {
        MockHttpResponder responder = nullptr;
        void* responderCtx = nullptr;
        std::vector<std::pair<std::string, MockHttpResponse>> queue;
        std::vector<std::string> requestedUrls;
    };

    static MockRegistryState& _mockRegistry() {
        static MockRegistryState s;
        return s;
    }

    static void setMockResponder(MockHttpResponder fn, void* ctx = nullptr) {
        auto& reg = _mockRegistry();
        reg.responder = fn;
        reg.responderCtx = ctx;
    }

    static void enqueueMockResponse(const std::string& urlOrWildcard, const MockHttpResponse& resp) {
        _mockRegistry().queue.emplace_back(urlOrWildcard, resp);
    }

    static void resetMocks() {
        auto& reg = _mockRegistry();
        reg.responder = nullptr;
        reg.responderCtx = nullptr;
        reg.queue.clear();
        reg.requestedUrls.clear();
    }

    static const std::vector<std::string>& mockRequestedUrls() {
        return _mockRegistry().requestedUrls;
    }

    ~HTTPClient() {
        if (_client != nullptr) {
            if (!NetworkClient::isAlive(_client)) {
                std::fprintf(stderr, "FATAL: HTTPClient::~HTTPClient() dangling WiFiClient* %p (use-after-free)\n",
                             static_cast<const void*>(_client));
                std::abort();
            }
            _client->stop();
        }
    }

    bool begin(WiFiClient& client, String url) {
        _client = &client;
        return begin(url);
    }

    bool begin(const String& url) {
        _lastUrl = url.c_str();
        _ownedMockStream.clearMockData();

        auto& reg = _mockRegistry();
        if (reg.responder != nullptr) {
            reg.requestedUrls.push_back(_lastUrl);
            return applyMockResponse_(reg.responder(_lastUrl, reg.responderCtx));
        }

        if (!reg.queue.empty()) {
            for (auto it = reg.queue.begin(); it != reg.queue.end(); ++it) {
                if (it->first.empty() || it->first == _lastUrl) {
                    MockHttpResponse resp = std::move(it->second);
                    reg.queue.erase(it);
                    reg.requestedUrls.push_back(_lastUrl);
                    return applyMockResponse_(resp);
                }
            }
        }

        return _mockBeginSuccess;
    }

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
    void end() {
        if (connected()) {
            _client = nullptr;
        }
    }

    // Mock configuration and inspection fields for native tests
    WiFiClient* _client = nullptr;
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

private:
    bool applyMockResponse_(const MockHttpResponse& resp) {
        _mockBeginSuccess = resp.beginSuccess;
        _mockGetCode = resp.statusCode;
        _mockLocation = resp.location;
        _mockSize = (resp.sizeOverride >= 0) ? resp.sizeOverride : static_cast<int>(resp.body.size());
        _mockConnected = false;
        _ownedMockStream.setMockData(resp.body);
        _mockStream = &_ownedMockStream;
        return _mockBeginSuccess;
    }

    WiFiClient _ownedMockStream;
};
