// porta::log: declared areas, level specs, per-area filtering, formatting into a sink, and the
// compile-time strip (log_strip.cpp, built with a higher PORTA_LOG_ACTIVE_LEVEL).
#include "porta/log.hpp"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

int logStrippedBelowInfo();
bool logDebugCompiledIn();

namespace {

const porta::log::Area kNet{"net"};
const porta::log::Area kUi{"Ui"};
const porta::log::Area kUiAnim{"uianim"};

int failures = 0;
void check(bool ok, const char* what) {
    std::printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) failures++;
}

} // namespace

int main() {
    std::printf("log tests\n");
    using porta::log::Level;

    std::vector<std::string> got;
    std::source_location lastWhere;
    porta::log::setSink([&](const porta::log::Record& r) {
        got.push_back(std::string(porta::log::name(r.area)) + "/" + porta::log::name(r.level) + ": " +
                      std::string(r.message));
        lastWhere = r.where;
    });

    // Areas and names.
    check(porta::log::name(kUi) == "ui", "area names are lowercased");
    check(porta::log::areaFromName("UiAnim") == kUiAnim, "area names ignore case");
    check(porta::log::Area("NET") == kNet, "the same name declared twice is one area");
    check(!(kNet == kUi), "different names are different areas");
    check(!porta::log::areaFromName("nope"), "unknown area name");
    check(porta::log::levelFromName("warning") == Level::Warn, "\"warning\" is warn");

    // Specs: a bare level for every area, then per-area overrides.
    check(porta::log::configure("warn, net=debug ,uianim=trace"), "spec parses");
    check(porta::log::level(kNet) == Level::Debug, "net=debug");
    check(porta::log::level(kUiAnim) == Level::Trace, "uianim=trace");
    check(porta::log::level(kUi) == Level::Warn, "bare level applies to the rest");
    check(!porta::log::configure("net=loud,ui=info"), "a bad level is reported");
    check(porta::log::level(kNet) == Level::Debug && porta::log::level(kUi) == Level::Info,
          "good items in a bad spec still apply");

    // An area a spec names before it is declared takes that level when it is.
    check(porta::log::configure("late=error,typo=debug"), "a spec may name areas not declared yet");
    const porta::log::Area late{"late"};
    check(porta::log::level(late) == Level::Error, "the late area took its level");
    const std::vector<std::string> undeclared = porta::log::undeclaredAreas();
    check(undeclared.size() == 1 && undeclared[0] == "typo", "names no area claimed are listed");
    const porta::log::Area fresh{"fresh"};
    check(porta::log::level(fresh) == Level::Warn, "a new area has the last bare level");

    // Filtering and formatting.
    got.clear();
    PORTA_DEBUG(kNet, "chunk {},{}: {}", 3, -4, std::string("ok"));
    PORTA_TRACE(kNet, "below net's level");
    PORTA_INFO(kUi, "ui {}", 1.5);
    PORTA_DEBUG(kUi, "below ui's level");
    check(got.size() == 2, "only messages at or above the area's level");
    check(got.size() > 0 && got[0] == "net/debug: chunk 3,-4: ok", "std::format arguments");
    check(got.size() > 1 && got[1] == "ui/info: ui 1.5", "second area");
    const unsigned line = __LINE__ + 1;
    PORTA_INFO(kUi, "where");
    check(lastWhere.line() == line && std::string_view(lastWhere.file_name()).ends_with("log_tests.cpp"),
          "a record carries its call site");

    porta::log::setLevel(kNet, Level::Off);
    got.clear();
    PORTA_FATAL(kNet, "off means off");
    check(got.empty(), "off silences even fatal");
    check(PORTA_LOG_ENABLED(Debug, kUiAnim) && !PORTA_LOG_ENABLED(Debug, kUi), "PORTA_LOG_ENABLED follows the levels");

    // Compile-time strip: below the TU's active level nothing runs, whatever the run-time level.
    porta::log::setLevel(Level::Trace);
    got.clear();
    check(logStrippedBelowInfo() == 1, "stripped levels don't evaluate their arguments");
    check(got.size() == 1 && got[0] == "core/info: kept 1", "the live level still writes");
    check(!logDebugCompiledIn(), "PORTA_LOG_ENABLED is false for a stripped level");

    // More areas than there is room for: the extra ones share the first.
    porta::log::Area last = kNet;
    for (size_t i = 0; i < porta::log::kMaxAreas + 4; ++i) last = porta::log::Area("filler" + std::to_string(i));
    check(last == porta::log::kCore, "an area past the limit is the first area");

    porta::log::setSink({});
    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
