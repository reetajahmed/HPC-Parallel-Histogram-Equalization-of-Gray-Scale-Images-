#pragma once

#include <chrono>

namespace phe {

// Monotonic wall-clock timer; starts on construction.
class Timer {
public:
    Timer();
    void reset();
    double elapsedMs() const;

private:
    std::chrono::steady_clock::time_point start_;
};

// Durations in milliseconds. For MPI: barrier before each timed stage, then
// report the maximum over all ranks (MPI_Reduce with MPI_MAX).
struct StageTimes {
    double loadMs = 0.0;
    double histogramMs = 0.0;
    double cdfLutMs = 0.0;
    double transformMs = 0.0;
    double saveMs = 0.0;
    double totalMs = 0.0;
    // MPI only (stay 0 in the sequential and OpenMP versions):
    // scatterMs: dimension broadcast + sending the pixels to the ranks
    //            (MPI_Scatterv)
    // gatherMs:  output allocation on rank 0 + collecting the equalized
    //            pixels back on rank 0 (MPI_Gatherv)
    double scatterMs = 0.0;
    double gatherMs = 0.0;
};

}  // namespace phe
