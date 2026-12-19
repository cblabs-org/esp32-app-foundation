#pragma once
#include <map>
#include <string>
#include <vector>
#include <cstdint>
#include <cstring>

class Preferences {
public:
    static std::map<std::string, std::map<std::string, std::vector<uint8_t>>>& _sharedStore() {
        static std::map<std::string, std::map<std::string, std::vector<uint8_t>>> s;
        return s;
    }

    static void resetMockStorage() {
        _sharedStore().clear();
    }

    bool begin(const char* name, bool readOnly = false) {
        _namespace = name ? name : "";
        _readOnly = readOnly;
        return true;
    }
    void end() {}

    uint32_t getUInt(const char* key, uint32_t defaultValue = 0) {
        if (!key) return defaultValue;
        auto& nsMap = _sharedStore()[_namespace];
        auto it = nsMap.find(key);
        if (it == nsMap.end() || it->second.size() != sizeof(uint32_t)) {
            return defaultValue;
        }
        uint32_t value = defaultValue;
        std::memcpy(&value, it->second.data(), sizeof(uint32_t));
        return value;
    }

    size_t putUInt(const char* key, uint32_t value) {
        if (!key || _readOnly) return 0;
        return putBytes(key, &value, sizeof(uint32_t));
    }

    size_t putBytes(const char* key, const void* value, size_t len) {
        if (!key || _readOnly) return 0;
        const auto* bytes = static_cast<const uint8_t*>(value);
        std::vector<uint8_t> data(bytes, bytes + len);
        _sharedStore()[_namespace][key] = data;
        return len;
    }

    size_t getBytes(const char* key, void* buf, size_t maxLen) {
        if (!key) return 0;
        auto& nsMap = _sharedStore()[_namespace];
        auto it = nsMap.find(key);
        if (it != nsMap.end()) {
            size_t copyLen = maxLen < it->second.size() ? maxLen : it->second.size();
            std::memcpy(buf, it->second.data(), copyLen);
            return copyLen;
        }
        return 0;
    }

    size_t getBytesLength(const char* key) {
        if (!key) return 0;
        auto& nsMap = _sharedStore()[_namespace];
        auto it = nsMap.find(key);
        if (it != nsMap.end()) {
            return it->second.size();
        }
        return 0;
    }

    size_t putString(const char* key, const char* value) {
        if (!value) return 0;
        return putBytes(key, value, std::strlen(value) + 1);
    }

    size_t getString(const char* key, char* value, size_t maxLen) {
        return getBytes(key, value, maxLen);
    }

    bool isKey(const char* key) {
        if (!key) return false;
        auto& nsMap = _sharedStore()[_namespace];
        return nsMap.find(key) != nsMap.end();
    }

    bool clear() {
        if (_readOnly) return false;
        _sharedStore()[_namespace].clear();
        return true;
    }

    bool remove(const char* key) {
        if (!key || _readOnly) return false;
        auto& nsMap = _sharedStore()[_namespace];
        return nsMap.erase(key) > 0;
    }

private:
    std::string _namespace;
    bool _readOnly = false;
};

