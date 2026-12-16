// Logging: every message has a level and an area.
//
//   inline const porta::log::Area kNet{"net"};
//   ...
//   PORTA_INFO(kNet, "connected to {}:{}", host, port);
//   PORTA_DEBUG(kNet, "{} bytes", size);
//
// An area is a named part of a program. A library or an application declares its own, at namespace
// scope; two declared with the same name are the same area.
//
// Two filters:
// - Compile time: levels below PORTA_LOG_ACTIVE_LEVEL are discarded statements. Their arguments are
//   never evaluated and their text isn't in the binary, but the format is still checked against
//   the arguments.
// - Run time: a level per area, Info by default, set by setLevel or by a spec such as
//   "info,net=debug" given to configure. The PORTA_LOG environment variable is such a spec.
//
// Messages go to a sink, stderr unless setSink installs another. Thread-safe.
#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <optional>
#include <source_location>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifndef PORTA_LOG_ACTIVE_LEVEL
#define PORTA_LOG_ACTIVE_LEVEL 0 // Trace: everything compiled in
#endif

namespace porta::log {

enum class Level : uint8_t { Trace, Debug, Info, Warn, Error, Fatal, Off };

// How many different areas a program may declare. One declared past this shares the first area.
inline constexpr size_t kMaxAreas = 64;

// A named area. Declare one as a namespace-scope constant, before the code that logs to it; names
// are lowercased. Used before its constructor has run (from another file's static initializer), it
// is the first area declared.
class Area {
public:
    explicit Area(std::string_view name);

    uint8_t index() const { return mIndex; }
    friend bool operator==(Area lhs, Area rhs) { return lhs.mIndex == rhs.mIndex; }

private:
    uint8_t mIndex = 0;
};

// The area of porta's own messages. Declared first, so it is also where a message lands whose area
// could not be told.
inline const Area kCore{"core"};

const char* name(Level level);
std::string_view name(Area area);
std::optional<Level> levelFromName(std::string_view name);
std::optional<Area> areaFromName(std::string_view name); // of the areas declared so far

namespace detail {
// Each area's level XOR Info, so the zero they start with (before anything has configured them,
// while static initializers may already log) is Info.
inline std::atomic<uint8_t> gLevels[kMaxAreas] = {};
constexpr uint8_t kStoredInfo = static_cast<uint8_t>(Level::Info);
} // namespace detail

// Whether a message at `level` in `area` would be written: one relaxed load.
inline bool enabled(Area area, Level level) {
    const uint8_t threshold = detail::gLevels[area.index()].load(std::memory_order_relaxed) ^ detail::kStoredInfo;
    return static_cast<uint8_t>(level) >= threshold && level != Level::Off;
}
Level level(Area area);
void setLevel(Area area, Level level);
void setLevel(Level level); // every area, including those declared later

// Applies a spec like "info,net=debug,ui=trace" on top of the current levels: a bare level is every
// area's, name=level one area's. An area that isn't declared yet takes its level when it is. False
// if a level's name was not understood (the rest of the spec still applies).
bool configure(std::string_view spec);
// Area names a spec gave a level to that no area has been declared with: most likely misspelt.
std::vector<std::string> undeclaredAreas();

struct Record {
    Area area;
    Level level;
    double seconds; // since the process started
    std::string_view message;
    std::source_location where; // the call site (stderr shows it for errors)
};
using Sink = std::function<void(const Record&)>;
void setSink(Sink sink); // empty: back to stderr

void write(Area area, Level level, std::string_view message,
           std::source_location where = std::source_location::current());

template <class... Args>
void print(std::source_location where, Area area, Level level, std::format_string<Args...> fmt, Args&&... args) {
    write(area, level, std::format(fmt, std::forward<Args>(args)...), where);
}

} // namespace porta::log

// The level checks read PORTA_LOG_ACTIVE_LEVEL itself, not a constant from it, so translation units
// may differ.
#define PORTA_LOG_AT(lvl, area, ...)                                                                               \
    do {                                                                                                           \
        if constexpr (static_cast<int>(::porta::log::Level::lvl) >= PORTA_LOG_ACTIVE_LEVEL) {                      \
            if (::porta::log::enabled(area, ::porta::log::Level::lvl))                                             \
                ::porta::log::print(std::source_location::current(), area, ::porta::log::Level::lvl, __VA_ARGS__); \
        }                                                                                                          \
    } while (0)

#define PORTA_TRACE(area, ...) PORTA_LOG_AT(Trace, area, __VA_ARGS__)
#define PORTA_DEBUG(area, ...) PORTA_LOG_AT(Debug, area, __VA_ARGS__)
#define PORTA_INFO(area, ...) PORTA_LOG_AT(Info, area, __VA_ARGS__)
#define PORTA_WARN(area, ...) PORTA_LOG_AT(Warn, area, __VA_ARGS__)
#define PORTA_ERROR(area, ...) PORTA_LOG_AT(Error, area, __VA_ARGS__)
#define PORTA_FATAL(area, ...) PORTA_LOG_AT(Fatal, area, __VA_ARGS__)
// Whether a level/area would be written (and is compiled in), for work done only to log:
//   if (PORTA_LOG_ENABLED(Debug, kNet)) { std::string dump = ...; PORTA_DEBUG(kNet, "{}", dump); }
#define PORTA_LOG_ENABLED(lvl, area)                                         \
    (static_cast<int>(::porta::log::Level::lvl) >= PORTA_LOG_ACTIVE_LEVEL && \
     ::porta::log::enabled(area, ::porta::log::Level::lvl))
