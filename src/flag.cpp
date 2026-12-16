#include "porta/flag.hpp"

#include "porta/log.hpp"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <utility>

#if defined(__APPLE__)
#include <crt_externs.h>
#else
extern char** environ;
#endif

namespace porta {

namespace flags {
// The default, replaced at link time by a program's own definition.
[[gnu::weak]] void prepareEnvironment() {}
} // namespace flags

namespace {

using Variables = std::vector<std::pair<std::string, std::string>>;

// The environment as it was on first use, sorted by name. First use is during static
// initialisation (the first Flag constructed), so this is the environment at launch.
const Variables& snapshot() {
    static const Variables vars = [] {
        flags::prepareEnvironment();
        Variables v;
#if defined(__APPLE__)
        char** env = *_NSGetEnviron();
#else
        char** env = environ;
#endif
        for (; env && *env; ++env) {
            const std::string_view entry = *env;
            const size_t eq = entry.find('=');
            if (eq == std::string_view::npos || eq == 0) continue;
            v.emplace_back(std::string(entry.substr(0, eq)), std::string(entry.substr(eq + 1)));
        }
        std::stable_sort(v.begin(), v.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        // The first of duplicate names wins, as getenv's lookup does.
        v.erase(std::unique(v.begin(), v.end(), [](const auto& a, const auto& b) { return a.first == b.first; }),
                v.end());
        return v;
    }();
    return vars;
}

std::optional<std::string> lookup(std::string_view name) {
    const Variables& vars = snapshot();
    const auto it = std::lower_bound(vars.begin(), vars.end(), name,
                                     [](const auto& var, std::string_view n) { return var.first < n; });
    if (it == vars.end() || it->first != name) return std::nullopt;
    return it->second;
}

// Appended to only while flags are constructed, before main.
std::vector<const Flag*>& registry() {
    static std::vector<const Flag*> flags;
    return flags;
}

template <class T>
std::optional<T> parseInteger(std::string_view s) {
    T v{};
    const auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
    if (ec != std::errc() || end != s.data() + s.size()) return std::nullopt;
    return v;
}

template <class T>
std::optional<T> parseFloating(const char* s) {
    errno = 0;
    char* end = nullptr;
    const T v = std::is_same_v<T, float> ? static_cast<T>(std::strtof(s, &end)) : static_cast<T>(std::strtod(s, &end));
    if (end == s || *end != '\0' || errno == ERANGE) return std::nullopt;
    return v;
}

bool equalsIgnoreCase(std::string_view a, std::string_view b) {
    return std::ranges::equal(a, b, [](char x, char y) {
        return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
    });
}

std::optional<bool> parseBool(std::string_view s) {
    for (const char* yes : {"1", "true", "yes", "on"})
        if (equalsIgnoreCase(s, yes)) return true;
    for (const char* no : {"0", "false", "no", "off"})
        if (equalsIgnoreCase(s, no)) return false;
    return std::nullopt;
}

} // namespace

Flag::Flag(FlagName name, std::string_view help) : mName(name.value), mHelp(help), mValue(lookup(name.value)) {
    registry().push_back(this);
}

void Flag::warnUnparsable(const char* type) const {
    if (!mWarned.exchange(true))
        PORTA_WARN(log::kCore, "{}=\"{}\" is not a valid {}; using the default", mName, *mValue, type);
}

template <>
int Flag::as<int>(int fallback) const {
    if (!mValue || mValue->empty()) return fallback;
    if (auto v = parseInteger<int>(*mValue)) return *v;
    warnUnparsable("int");
    return fallback;
}

template <>
long Flag::as<long>(long fallback) const {
    if (!mValue || mValue->empty()) return fallback;
    if (auto v = parseInteger<long>(*mValue)) return *v;
    warnUnparsable("integer");
    return fallback;
}

template <>
unsigned Flag::as<unsigned>(unsigned fallback) const {
    if (!mValue || mValue->empty()) return fallback;
    if (auto v = parseInteger<unsigned>(*mValue)) return *v;
    warnUnparsable("unsigned integer");
    return fallback;
}

template <>
float Flag::as<float>(float fallback) const {
    if (!mValue || mValue->empty()) return fallback;
    if (auto v = parseFloating<float>(mValue->c_str())) return *v;
    warnUnparsable("number");
    return fallback;
}

template <>
double Flag::as<double>(double fallback) const {
    if (!mValue || mValue->empty()) return fallback;
    if (auto v = parseFloating<double>(mValue->c_str())) return *v;
    warnUnparsable("number");
    return fallback;
}

template <>
bool Flag::as<bool>(bool fallback) const {
    if (!mValue || mValue->empty()) return fallback;
    if (auto v = parseBool(*mValue)) return *v;
    warnUnparsable("boolean");
    return fallback;
}

namespace flags {

const Flag home{"HOME", "the user's home directory"};

std::vector<const Flag*> all() {
    std::vector<const Flag*> flags = registry();
    std::stable_sort(flags.begin(), flags.end(), [](const Flag* a, const Flag* b) { return a->name() < b->name(); });
    flags.erase(
        std::unique(flags.begin(), flags.end(), [](const Flag* a, const Flag* b) { return a->name() == b->name(); }),
        flags.end());
    return flags;
}

void boot(std::string_view prefix) {
    const std::vector<const Flag*> known = all();

    const std::string helpName = std::string(prefix) + "FLAGS";
    if (equalsIgnoreCase(lookup(helpName).value_or(""), "help")) {
        size_t width = 0;
        for (const Flag* f : known) width = std::max(width, f->name().size());
        for (const Flag* f : known)
            std::printf("%-*.*s  %.*s%s\n", static_cast<int>(width), static_cast<int>(f->name().size()),
                        f->name().data(), static_cast<int>(f->help().size()), f->help().data(),
                        f->isSet() ? "  [set]" : "");
        std::exit(0);
    }
    for (const auto& [name, value] : snapshot()) {
        if (!name.starts_with(prefix) || name == helpName) continue;
        const auto it = std::ranges::lower_bound(known, std::string_view(name), {}, &Flag::name);
        const bool claimed = it != known.end() && (*it)->name() == name;
        if (!claimed) PORTA_INFO(log::kCore, "{} is set but this program doesn't read it", name);
    }
}

} // namespace flags

} // namespace porta
