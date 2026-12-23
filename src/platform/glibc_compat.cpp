// Linux desktop / Steam Deck build only: lets the program run on systems with
// an older glibc than the build machine's. The C library here (2.39) renames
// strtol / strtoul to C23 versions (glibc 2.38+) and libstdc++ uses
// arc4random (2.36+); these local stand-ins call the long-standing versions,
// so the program needs glibc 2.35 at most (SteamOS 3.5 and later have more).
// (0.27.0: fmodf too - glibc 2.38 gave it a new version. 0.58.3: sscanf too - the test code's sscanf had made the
// program need glibc 2.38 since 0.54.0.)
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <ctime>
#if defined(TI4_SDL2) && defined(__GLIBC__)

extern "C" {
long ti4_strtol_old(const char* s, char** end, int base) __asm__("strtol");
unsigned long ti4_strtoul_old(const char* s, char** end, int base) __asm__("strtoul");

long __isoc23_strtol(const char* s, char** end, int base) { return ti4_strtol_old(s, end, base); }
unsigned long __isoc23_strtoul(const char* s, char** end, int base) { return ti4_strtoul_old(s, end, base); }
// (0.91.19: strtoull too - reading an invite code)
unsigned long long ti4_strtoull_old(const char* s, char** end, int base) __asm__("strtoull");
unsigned long long __isoc23_strtoull(const char* s, char** end, int base) { return ti4_strtoull_old(s, end, base); }

int ti4_vsscanf_old(const char* s, const char* fmt, va_list ap) __asm__("vsscanf");
int __isoc23_sscanf(const char* s, const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    const int r = ti4_vsscanf_old(s, fmt, ap);
    va_end(ap);
    return r;
}
int __isoc23_vsscanf(const char* s, const char* fmt, va_list ap) { return ti4_vsscanf_old(s, fmt, ap); }

// glibc 2.38 has a new fmodf; the game only needs it for animation phases
float fmodf(float x, float y) {
    if (y == 0.f) return 0.f;
    const double q = double(x) / double(y);
    const double t = q < 0 ? -double(int64_t(-q)) : double(int64_t(q));
    return float(double(x) - t * double(y));
}

uint32_t arc4random(void) {
    static uint64_t state = 0;
    if (!state) {
        if (FILE* f = std::fopen("/dev/urandom", "rb")) {
            if (std::fread(&state, sizeof state, 1, f) != 1) state = 0;
            std::fclose(f);
        }
        state ^= uint64_t(std::time(nullptr)) * 0x9E3779B97F4A7C15ull | 1;
    }
    state = state * 6364136223846793005ull + 1442695040888963407ull;  // PCG step
    const uint32_t x = uint32_t(((state >> 18) ^ state) >> 27);
    const uint32_t r = uint32_t(state >> 59);
    return (x >> r) | (x << ((32 - r) & 31));
}
}
#endif

// (0.91.6, the last Miyoo build) The Miyoo's glibc is older than the build machine's: since 0.91.1 the program asked for
// clock_gettime from glibc 2.17 (std::chrono's clocks - timing code in the PC screens, compiled into every build) and
// __cxa_thread_atexit_impl from glibc 2.18 (libstdc++ registers the destructors of `thread_local` objects with it - the
// rules' and the bots' caches became thread_local for the bot thread). Both are supplied here, from GLIBC_2.4 pieces: the
// clock by the system call itself, the destructors on a per-thread list that a pthread key runs when the thread ends (the
// main thread's are left to the end of the program, as nothing in them must happen before it).
#if defined(__arm__) && defined(__GLIBC__)
#include <pthread.h>
#include <cstdlib>
#include <sys/syscall.h>
#include <unistd.h>

extern "C" {
int clock_gettime(clockid_t id, struct timespec* ts) { return int(syscall(SYS_clock_gettime, id, ts)); }
// (0.91.35) the online code (in every build, though the Miyoo's title has no Online game) sets its sockets non-blocking with
// fcntl, which glibc 2.28 gave a new version on 32-bit ARM: the system call itself, from GLIBC_2.4's syscall
int fcntl(int fd, int cmd, ...) {
    va_list ap;
    va_start(ap, cmd);
    const long arg = va_arg(ap, long);
    va_end(ap);
    return int(syscall(SYS_fcntl, fd, cmd, arg));
}

namespace {
struct TlsDtor {
    void (*fn)(void*);
    void* obj;
    TlsDtor* next;
};
__thread TlsDtor* g_tlsDtors = nullptr;
pthread_key_t g_tlsKey;
pthread_once_t g_tlsOnce = PTHREAD_ONCE_INIT;
void runTlsDtors(void*) {
    while (TlsDtor* d = g_tlsDtors) {  // last registered first, as glibc does
        g_tlsDtors = d->next;
        d->fn(d->obj);
        std::free(d);
    }
}
void makeTlsKey() { pthread_key_create(&g_tlsKey, runTlsDtors); }
}  // namespace

int __cxa_thread_atexit_impl(void (*fn)(void*), void* obj, void* /*dso*/) {
    pthread_once(&g_tlsOnce, makeTlsKey);
    TlsDtor* d = static_cast<TlsDtor*>(std::malloc(sizeof(TlsDtor)));
    if (!d) return -1;
    d->fn = fn;
    d->obj = obj;
    d->next = g_tlsDtors;
    g_tlsDtors = d;
    pthread_setspecific(g_tlsKey, reinterpret_cast<void*>(1));  // (not null, so the key's destructor runs at the thread's end)
    return 0;
}
}
#endif
