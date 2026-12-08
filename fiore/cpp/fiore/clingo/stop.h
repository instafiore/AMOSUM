#pragma once
#include <atomic>
#include <csignal>
#include <clingo.h>

namespace fiore::clingo {

    inline volatile std::sig_atomic_t stopRequested = 0;

    inline std::atomic<clingo_control_t*> controlToInterrupt{nullptr};
    static_assert(std::atomic<clingo_control_t*>::is_always_lock_free);

}
