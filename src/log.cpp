#include "porta/log.hpp"

#include "porta/flag.hpp"

#include <array>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <iterator>
#include <mutex>
#include <unistd.h>

namespace porta::log {

namespace {

constexpr const char* kLevelNames[] = {"trace", "debug", "info", "warn", "error", "fatal", "off"};

const Flag kLog{"PORTA_LOG", "log levels: a level for every area, then area=level overrides (\"info,net=debug\")"};

const auto kStart = std::chrono::steady_clock::now();

// The areas declared so far, and the levels a spec gave to names no area has yet. Areas are declared
// during static initialisation, from any file, so this lives behind a function.
struct Registry {
    std::mutex mutex;
    std::array<std::string, kMaxAreas> names;
    size_t count = 0;
    std::vector<std::pair<std::string, Level>> waiting;
};
Registry& registry() {
    static Registry r;
    return r;
}

std::mutex& sinkMutex() {
    static std::mutex m;
    return m;
}
Sink& sink() {
    static Sink s;
    return s;
}

std::string lowercased(std::string_view s) {
    std::string out(s);
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

std::string_view trim(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.remove_suffix(1);
    return s;
}

void store(size_t index, Level level) {
    detail::gLevels[index].store(static_cast<uint8_t>(level) ^ detail::kStoredInfo, std::memory_order_relaxed);
}

// The index of the area called `name` (lowercase), if one is declared. Call with the mutex held.
std::optional<size_t> find(const Registry& r, std::string_view name) {
    for (size_t i = 0; i < r.count; ++i)
        if (r.names[i] == name) return i;
    return std::nullopt;
}

void writeStderr(const Record& r) {
    static const bool color = isatty(STDERR_FILENO);
    static constexpr char kLetters[] = "TDIWEF";
    static constexpr const char* kColors[] = {"\x1b[2m", "\x1b[36m", "", "\x1b[33m", "\x1b[31m", "\x1b[1;31m"};
    const int l = static_cast<int>(r.level);
    const bool tint = color && kColors[l][0];
    const std::string_view area = name(r.area);
    std::fprintf(stderr, "[%9.3f] %s%c %.*s:%s %.*s", r.seconds, tint ? kColors[l] : "", kLetters[l],
                 static_cast<int>(area.size()), area.data(), tint ? "\x1b[0m" : "", static_cast<int>(r.message.size()),
                 r.message.data());

    if (r.level >= Level::Error) { // where it came from: the file's name (no directories) and line
        const std::string_view file = r.where.file_name();
        const size_t slash = file.find_last_of('/');
        const std::string_view base = slash == std::string_view::npos ? file : file.substr(slash + 1);
        std::fprintf(stderr, " (%.*s:%u)", static_cast<int>(base.size()), base.data(),
                     static_cast<unsigned>(r.where.line()));
    }
    std::fputc('\n', stderr);
}

// Before main. Areas declared earlier or later both take the levels it names.
const bool kConfigured = [] {
    const char* spec = kLog.c_str();
    if (spec && !configure(spec)) std::fprintf(stderr, "PORTA_LOG: skipped unknown levels in \"%s\"\n", spec);
    return true;
}();

} // namespace

Area::Area(std::string_view name) {
    Registry& r = registry();
    const std::string wanted = lowercased(name);
    const std::lock_guard lock(r.mutex);

    if (const auto known = find(r, wanted)) {
        mIndex = static_cast<uint8_t>(*known);
        return;
    }
    if (r.count == kMaxAreas) return; // full: it shares the first area

    mIndex = static_cast<uint8_t>(r.count);
    r.names[r.count++] = wanted;

    // A spec named this area before it was declared.
    std::erase_if(r.waiting, [&](const auto& entry) {
        if (entry.first != wanted) return false;
        store(mIndex, entry.second);
        return true;
    });
}

const char* name(Level level) { return kLevelNames[static_cast<size_t>(level)]; }

std::string_view name(Area area) {
    Registry& r = registry();
    const std::lock_guard lock(r.mutex);
    return area.index() < r.count ? std::string_view(r.names[area.index()]) : std::string_view("?");
}

std::optional<Level> levelFromName(std::string_view n) {
    const std::string wanted = lowercased(n);
    for (size_t i = 0; i < std::size(kLevelNames); ++i)
        if (wanted == kLevelNames[i]) return static_cast<Level>(i);
    if (wanted == "warning") return Level::Warn;
    return std::nullopt;
}

std::optional<Area> areaFromName(std::string_view n) {
    const std::string wanted = lowercased(n);
    {
        Registry& r = registry();
        const std::lock_guard lock(r.mutex);
        if (!find(r, wanted)) return std::nullopt;
    }
    return Area(wanted); // declared: this finds it again
}

Level level(Area area) {
    return static_cast<Level>(detail::gLevels[area.index()].load(std::memory_order_relaxed) ^ detail::kStoredInfo);
}

void setLevel(Area area, Level level) { store(area.index(), level); }

void setLevel(Level level) {
    Registry& r = registry();
    const std::lock_guard lock(r.mutex);
    for (size_t i = 0; i < kMaxAreas; ++i) store(i, level);
    r.waiting.clear(); // the bare level replaces what earlier specs asked for
}

bool configure(std::string_view spec) {
    bool ok = true;
    while (!spec.empty()) {
        const size_t comma = spec.find(',');
        const std::string_view item = trim(spec.substr(0, comma));
        spec = comma == std::string_view::npos ? std::string_view() : spec.substr(comma + 1);
        if (item.empty()) continue;

        const size_t eq = item.find('=');
        const auto wantedLevel = levelFromName(trim(eq == std::string_view::npos ? item : item.substr(eq + 1)));
        if (!wantedLevel) {
            ok = false;
            continue;
        }
        if (eq == std::string_view::npos) { // a bare level: every area
            setLevel(*wantedLevel);
            continue;
        }

        const std::string areaName = lowercased(trim(item.substr(0, eq)));
        Registry& r = registry();
        const std::lock_guard lock(r.mutex);
        if (const auto known = find(r, areaName)) store(*known, *wantedLevel);
        else r.waiting.emplace_back(areaName, *wantedLevel);
    }
    return ok;
}

std::vector<std::string> undeclaredAreas() {
    Registry& r = registry();
    const std::lock_guard lock(r.mutex);
    std::vector<std::string> names;
    for (const auto& entry : r.waiting) names.push_back(entry.first);
    return names;
}

void setSink(Sink s) {
    const std::lock_guard lock(sinkMutex());
    sink() = std::move(s);
}

void write(Area area, Level level, std::string_view message, std::source_location where) {
    (void)kConfigured;
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - kStart).count();
    const Record r{area, level, seconds, message, where};
    const std::lock_guard lock(sinkMutex());
    if (sink()) sink()(r);
    else writeStderr(r);
}

} // namespace porta::log
