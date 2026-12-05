#include <cstdio>
#include <ctime>
#include <string>

#include "platform/platform.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

void monotonicNow(timespec* ts) {
    static const long long freq = [] {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return f.QuadPart;
    }();
    LARGE_INTEGER c;
    QueryPerformanceCounter(&c);
    ts->tv_sec = time_t(c.QuadPart / freq);
    ts->tv_nsec = long((c.QuadPart % freq) * 1000000000LL / freq);
}

void sleepMs(uint32_t ms) { Sleep(ms); }  // 1 ms accurate: the window backend calls timeBeginPeriod(1)

bool replaceFile(const std::string& from, const std::string& to) {
    return MoveFileExA(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}

std::unique_ptr<Platform> makeFbdevPlatform() { return nullptr; }
std::unique_ptr<Platform> makeSdlPlatform() { return nullptr; }

#else
#ifndef __APPLE__
#include <sys/syscall.h>
#endif
#include <unistd.h>

// clock_gettime is called through syscall() so the program only needs glibc
// features that every Miyoo firmware has (the libc wrapper needs glibc 2.17).
// (macOS has no such system call - its clock_gettime is the plain library one)
void monotonicNow(timespec* ts) {
#ifdef __APPLE__
    if (clock_gettime(CLOCK_MONOTONIC, ts) != 0) {
#else
    if (syscall(SYS_clock_gettime, CLOCK_MONOTONIC, ts) != 0) {
#endif
        ts->tv_sec = 0;
        ts->tv_nsec = 0;
    }
}

void sleepMs(uint32_t ms) {
    timespec ts{};
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = long(ms % 1000) * 1000000L;
    nanosleep(&ts, nullptr);
}

bool replaceFile(const std::string& from, const std::string& to) { return std::rename(from.c_str(), to.c_str()) == 0; }

std::unique_ptr<Platform> makeWin32Platform() { return nullptr; }
#ifdef __APPLE__
// (macOS: no framebuffer device and no SDL 1.2 - fbdev.cpp and sdl12.cpp aren't built)
std::unique_ptr<Platform> makeFbdevPlatform() { return nullptr; }
std::unique_ptr<Platform> makeSdlPlatform() { return nullptr; }
#endif
#endif
#ifndef TI4_SDL2
std::unique_ptr<Platform> makeSdl2Platform() { return nullptr; }
#endif

// The system's clock counts from the computer's start. The game's timers begin at 0 and are compared as int32_t(now - timer),
// so a clock past 2^31 ms (a computer on for 25-50 days) would make them all look like they are still to come, and a game
// would wait for its first event for ever. So whole 2^30 ms (12.4 days) are taken off when the program starts: it always
// starts below 2^30, with at least 12 days to go. (Not from 0: new games take their seeds from this clock.)
uint32_t monotonicMs() {
    timespec ts{};
    monotonicNow(&ts);
    const uint64_t ms = uint64_t(ts.tv_sec) * 1000u + uint64_t(ts.tv_nsec) / 1000000u;
    static const uint64_t skip = ms & ~uint64_t((1u << 30) - 1);
    return uint32_t(ms - skip);
}
