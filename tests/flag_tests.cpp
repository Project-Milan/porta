// porta::Flag: values taken from the environment before main, parsed on query. CTest runs this
// with the FLAG_TEST_* variables below set (CMakeLists.txt); run by hand, those checks are skipped.
#include "porta/flag.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string_view>

namespace {

const porta::Flag kInt{"FLAG_TEST_INT", "an integer"};
const porta::Flag kFloat{"FLAG_TEST_FLOAT", "a number"};
const porta::Flag kBool{"FLAG_TEST_BOOL", "a boolean"};
const porta::Flag kEmpty{"FLAG_TEST_EMPTY", "set, but empty"};
const porta::Flag kGarbage{"FLAG_TEST_GARBAGE", "not a number"};
const porta::Flag kUnset{"FLAG_TEST_UNSET", "never set"};
const porta::Flag kIntAgain{"FLAG_TEST_INT", "the same name, declared twice"};

int failures = 0;
void check(bool ok, const char* what) {
    std::printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) failures++;
}

} // namespace

int main() {
    std::printf("flag tests\n");

    check(!kUnset && !kUnset.isSet() && kUnset.c_str() == nullptr, "unset: not set, no C string");
    check(kUnset.str("dflt") == "dflt" && kUnset.as<int>(7) == 7, "unset: the fallbacks");

    const std::vector<const porta::Flag*> all = porta::flags::all();
    check(std::ranges::is_sorted(all, {}, &porta::Flag::name), "all() is sorted by name");
    check(std::ranges::count(all, std::string_view("FLAG_TEST_INT"), &porta::Flag::name) == 1,
          "all() lists a name declared twice once");
    check(std::ranges::count(all, std::string_view("FLAG_TEST_UNSET"), &porta::Flag::name) == 1,
          "all() lists unset flags too");
    check(std::ranges::count(all, std::string_view("HOME"), &porta::Flag::name) == 1, "porta's own HOME flag");

    if (!kInt) {
        std::printf("  SKIP: FLAG_TEST_* not set (run through ctest)\n");
        return failures ? 1 : 0;
    }
    check(kInt.as<int>(0) == -42 && kInt.as<long>(0) == -42 && kInt.str() == "-42", "an integer");
    check(kInt.as<unsigned>(5) == 5, "a negative unsigned falls back");
    check(kIntAgain.as<int>(0) == -42, "the same name read twice agrees");
    check(kFloat.as<float>(0) == 2.5f && kFloat.as<double>(0) == 2.5, "a number");
    check(kFloat.as<int>(3) == 3, "a fractional int falls back");
    check(kBool.as<bool>(false), "a boolean (\"Yes\")");
    check(kEmpty.isSet() && kEmpty && std::string_view(kEmpty.c_str()).empty(), "empty: set, an empty C string");
    check(kEmpty.str("dflt") == "dflt" && kEmpty.as<int>(9) == 9, "empty: the fallbacks");
    check(kGarbage.as<int>(11) == 11 && kGarbage.as<float>(1.5f) == 1.5f && kGarbage.as<bool>(true),
          "garbage: the fallbacks");
    check(kGarbage.str() == "12abc", "garbage: the raw string");

    std::printf("%s\n", failures ? "FAILED" : "all passed");
    return failures ? 1 : 0;
}
