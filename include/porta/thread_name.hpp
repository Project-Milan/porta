// Thread names: what `top -H`, a profiler or a debugger shows for a thread (Linux keeps 15 characters).
// On Linux a thread starts with the name of the thread that created it, so naming a thread before it
// starts a library's threads (miniaudio's, RakNet's) labels those too: ScopedThreadName.
#pragma once
#include <pthread.h>

#include <array>
#include <string>

namespace porta {

inline void setThreadName(const char* name) {
#if defined(__APPLE__)
    pthread_setname_np(name);
#else
    std::array<char, 16> cut{};
    for (size_t i = 0; i + 1 < cut.size() && name[i]; ++i) cut[i] = name[i];
    pthread_setname_np(pthread_self(), cut.data());
#endif
}

inline std::string threadName() {
    std::array<char, 64> buf{};
    if (pthread_getname_np(pthread_self(), buf.data(), buf.size()) != 0) return {};
    return buf.data();
}

// The calling thread named `name` while it lives (threads it starts meanwhile take the name), then its
// own name again.
class ScopedThreadName {
public:
    explicit ScopedThreadName(const char* name) : mWas(threadName()) { setThreadName(name); }
    ~ScopedThreadName() { setThreadName(mWas.c_str()); }
    ScopedThreadName(const ScopedThreadName&) = delete;
    ScopedThreadName& operator=(const ScopedThreadName&) = delete;

private:
    std::string mWas;
};

} // namespace porta
