#include "common/timer.h"

namespace phe {

Timer::Timer() : start_(std::chrono::steady_clock::now()) {}

void Timer::reset() { start_ = std::chrono::steady_clock::now(); }

double Timer::elapsedMs() const {
    return std::chrono::duration<double, std::milli>(
               std::chrono::steady_clock::now() - start_).count();
}

}  // namespace phe
