#pragma once
#include <cstddef>
#include <cstdint>

class UpdateClass {
public:
    int beginCalls = 0;
    int writeCalls = 0;
    int endCalls   = 0;
    int abortCalls = 0;

    void resetMockState() {
        beginCalls = 0;
        writeCalls = 0;
        endCalls   = 0;
        abortCalls = 0;
    }

    bool begin(size_t size = 0, int command = 0) { ++beginCalls; return true; }
    size_t write(uint8_t* data, size_t len) { ++writeCalls; return len; }
    bool end(bool evenIfRemaining = false) { ++endCalls; return true; }
    bool hasError() { return false; }
    const char* errorString() { return ""; }

    void abort() { ++abortCalls; }
    bool setMD5(const char * expected_md5) { return true; }
    size_t writeStream(class Stream &data) { return 0; }
};
#define UPDATE_SIZE_UNKNOWN 0xFFFFFFFF

inline UpdateClass Update;
