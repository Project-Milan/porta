// log_tests' compile-time half: this translation unit compiles in Info and up only, so its
// PORTA_DEBUG is a discarded statement (arguments never evaluated) while PORTA_INFO is live.
#undef PORTA_LOG_ACTIVE_LEVEL
#define PORTA_LOG_ACTIVE_LEVEL 2 // Info
#include "porta/log.hpp"

static int sEvaluated = 0;
static int touch() { return ++sEvaluated; }

int logStrippedBelowInfo() {
    sEvaluated = 0;
    PORTA_DEBUG(porta::log::kCore, "stripped {}", touch());
    PORTA_TRACE(porta::log::kCore, "stripped {}", touch());
    PORTA_INFO(porta::log::kCore, "kept {}", touch());
    return sEvaluated;
}

bool logDebugCompiledIn() { return PORTA_LOG_ENABLED(Debug, porta::log::kCore); }
