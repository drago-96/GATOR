#pragma once

#include <chrono>

namespace adaptor_signature_c::detail {

using Clock = std::chrono::steady_clock;

inline double elapsed_seconds(Clock::time_point start) {
    return std::chrono::duration<double>(Clock::now() - start).count();
}

} // namespace adaptor_signature_c::detail
