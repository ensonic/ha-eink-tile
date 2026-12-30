#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <algorithm>
#include <string>
#include <type_traits>

#ifndef PROGMEM
#define PROGMEM
#endif

inline uint8_t pgm_read_byte(const uint8_t* addr) {
    return *addr;
}

template <typename A, typename B>
constexpr typename std::common_type<A, B>::type max(A a, B b) {
    return (a > b) ? a : b;
}

template <typename A, typename B>
constexpr typename std::common_type<A, B>::type min(A a, B b) {
    return (a < b) ? a : b;
}

class String {
public:
    String() : _s() {}
    String(const char* s) : _s(s ? s : "") {}
    String(const std::string& s) : _s(s) {}

    size_t length() const { return _s.size(); }
    const char* c_str() const { return _s.c_str(); }

    bool operator==(const String& o) const { return _s == o._s; }
    bool operator!=(const String& o) const { return _s != o._s; }
    String operator+(const char* rhs) const { return String(_s + (rhs ? rhs : "")); }
    String operator+(const String& rhs) const { return String(_s + rhs._s); }

private:
    std::string _s;
};

struct MockSerial {
    void printf(const char* fmt, ...) {
        va_list ap;
        va_start(ap, fmt);
        vprintf(fmt, ap);
        va_end(ap);
    }
    void println(const char* s = "") {
        puts(s ? s : "");
    }
};

extern MockSerial Serial;
extern uint32_t gMockMillis;
extern struct tm gMockLocalTime;
extern bool gMockTimeValid;

inline uint32_t millis() {
    return gMockMillis;
}

inline bool getLocalTime(struct tm* info, uint32_t /*ms*/ = 5000) {
    if (!gMockTimeValid || !info) return false;
    *info = gMockLocalTime;
    return true;
}
