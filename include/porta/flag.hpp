// Flags: the process environment, read once before main, as immutable named values.
//
//   const porta::Flag kWorkers{"APP_WORKERS", "worker thread count (0..64)"};
//   ...
//   const int n = kWorkers.as<int>(defaultWorkers);
//   if (kNoVsync) ...
//
// The whole environment is copied on first use, which is during static initialisation, so every
// value is fixed before main and nothing reads the environment afterwards. A Flag takes its value
// when it is constructed: declare flags at namespace scope next to their use (never inside a
// function), with a literal name. Each registers itself, so a binary knows every flag it links:
// flags::boot("APP_") lists them when APP_FLAGS=help, and reports APP_* variables no flag claims.
#pragma once
#include <atomic>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace porta {

// A flag name, checked at compile time: a non-empty literal of A-Z, 0-9 and '_'.
struct FlagName {
    consteval FlagName(const char* s) : value(s) {
        if (value.empty()) throw "a flag needs a name";
        for (const char c : value)
            if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')) throw "flag names are A-Z, 0-9 and _";
    }
    std::string_view value;
};

class Flag {
public:
    Flag(FlagName name, std::string_view help);
    Flag(const Flag&) = delete;
    Flag& operator=(const Flag&) = delete;

    std::string_view name() const { return mName; }
    std::string_view help() const { return mHelp; }

    // Present in the environment, even with an empty value.
    bool isSet() const { return mValue.has_value(); }
    explicit operator bool() const { return isSet(); }

    // The value when set and non-empty, otherwise the fallback.
    std::string_view str(std::string_view fallback = {}) const {
        return mValue && !mValue->empty() ? std::string_view(*mValue) : fallback;
    }
    // The value as a C string, nullptr when unset.
    const char* c_str() const { return mValue ? mValue->c_str() : nullptr; }

    // The value parsed as int, long, unsigned, float, double or bool (1/true/yes/on, 0/false/no/off).
    // Unset or empty gives the fallback; so does a value that doesn't parse, with a warning.
    template <class T>
    T as(T fallback) const;

private:
    void warnUnparsable(const char* type) const;

    std::string_view mName;
    std::string_view mHelp;
    std::optional<std::string> mValue;
    mutable std::atomic<bool> mWarned{false};
};

template <>
int Flag::as<int>(int) const;
template <>
long Flag::as<long>(long) const;
template <>
unsigned Flag::as<unsigned>(unsigned) const;
template <>
float Flag::as<float>(float) const;
template <>
double Flag::as<double>(double) const;
template <>
bool Flag::as<bool>(bool) const;

namespace flags {

// HOME: the user's home directory.
extern const Flag home;

// Every flag linked into this binary, sorted by name; one entry per name.
std::vector<const Flag*> all();

// First thing in main, with the prefix the program's own variables share (such as "APP_"):
// <prefix>FLAGS=help prints all() and exits; otherwise logs the variables in the environment that
// start with the prefix and that no flag in this binary reads.
void boot(std::string_view prefix);

// Called once, just before the environment is copied. A program whose defaults depend on where it is
// installed defines this to put them into the environment (an app bundle pointing its data flags
// at itself, say); without a definition nothing happens. It runs during static initialisation, so it must
// not read a Flag or log.
void prepareEnvironment();

} // namespace flags

} // namespace porta
