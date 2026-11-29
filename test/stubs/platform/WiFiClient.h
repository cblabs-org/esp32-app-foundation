#pragma once
#include "Stream.h"
#include <algorithm>
#include <cstring>
#include <string>

class NetworkClient : public Stream {
public:
    virtual ~NetworkClient() = default;

    void setMockData(const std::string& data) {
        _hasMockData = true;
        _mockBuffer = data;
        _mockPos = 0;
    }

    void clearMockData() {
        _hasMockData = false;
        _mockBuffer.clear();
        _mockPos = 0;
    }

    int available() override {
        if (_hasMockData) {
            return static_cast<int>(_mockBuffer.size() - _mockPos);
        }
        return 1024;
    }

    int read() override {
        if (_hasMockData) {
            if (_mockPos >= _mockBuffer.size()) return -1;
            return static_cast<unsigned char>(_mockBuffer[_mockPos++]);
        }
        return -1;
    }

    int peek() override {
        if (_hasMockData) {
            if (_mockPos >= _mockBuffer.size()) return -1;
            return static_cast<unsigned char>(_mockBuffer[_mockPos]);
        }
        return -1;
    }

    virtual size_t readBytes(uint8_t *buffer, size_t length) {
        if (_hasMockData) {
            return readBytes(reinterpret_cast<char*>(buffer), length);
        }
        return length;
    }

    virtual void setTimeout(int timeout) {}

    size_t readBytes(char *buffer, size_t length) override {
        if (_hasMockData) {
            if (!buffer || length == 0 || _mockPos >= _mockBuffer.size()) return 0;
            size_t avail = _mockBuffer.size() - _mockPos;
            size_t toCopy = (std::min)(length, avail);
            std::memcpy(buffer, _mockBuffer.data() + _mockPos, toCopy);
            _mockPos += toCopy;
            return toCopy;
        }
        return length;
    }

private:
    bool _hasMockData = false;
    std::string _mockBuffer;
    size_t _mockPos = 0;
};


typedef NetworkClient WiFiClient;
