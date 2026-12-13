// Sequential vs OpenMP benchmark.
//
// Usage: benchmark_openmp <image-or-folder> [repetitions] [csv-file]
//
// Each image is loaded once; then equalizeSequential() and equalizeOpenMP()
// run on the same pixels. Timed: histogram + CDF/LUT + transform, the same
// stage boundaries in both versions. Not timed: loading and saving.
// Thread counts: 1, 2, 4, ... up to the OpenMP default (OMP_NUM_THREADS if
// set, otherwise the number of logical cores), which is always included.
// Each configuration runs once untimed (warm-up), then `repetitions` times;
// the median is reported.
#include <omp.h>

#include <algorithm>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <string>
#include <vector>

#include "common/image_io.h"
#include "common/timer.h"
#include "openmp/openmp.h"
#include "sequential/sequential.h"

using namespace std;
using namespace phe;
namespace fs = std::filesystem;

namespace {

struct Measurement {
    double totalMs = 0;  // histogram + CDF/LUT + transform
    double histogramMs = 0;
    double cdfLutMs = 0;
    double transformMs = 0;
};

double median(vector<double> values) {
    sort(values.begin(), values.end());
    const size_t mid = values.size() / 2;
    return values.size() % 2 ? values[mid] : (values[mid - 1] + values[mid]) / 2;
}

// Runs `equalize` once untimed, then `repetitions` times; returns the median
// of each stage and the last output.
template <typename Equalize>
Measurement measure(int repetitions, Equalize equalize, Image& output) {
    StageTimes times;
    output = equalize(times);  // warm-up: page faults, thread pool start
    vector<double> total, histogram, cdfLut, transform;
    for (int r = 0; r < repetitions; ++r) {
        output = equalize(times);
        histogram.push_back(times.histogramMs);
        cdfLut.push_back(times.cdfLutMs);
        transform.push_back(times.transformMs);
        total.push_back(times.histogramMs + times.cdfLutMs + times.transformMs);
    }
    return {median(total), median(histogram), median(cdfLut), median(transform)};
}

vector<int> threadCounts() {
    const int maxThreads = omp_get_max_threads();
    vector<int> counts;
    for (int t = 1; t < maxThreads; t *= 2) counts.push_back(t);
    counts.push_back(maxThreads);
    return counts;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2 || argc > 4) {
        cerr << "Usage: " << argv[0] << " <image-or-folder> [repetitions] [csv-file]\n";
        return 1;
    }
    const fs::path input = argv[1];
    const int repetitions = argc >= 3 ? atoi(argv[2]) : 5;
    if (repetitions < 1) {
        cerr << "repetitions must be a positive integer\n";
        return 1;
    }

    vector<fs::path> files;
    if (fs::is_directory(input)) {
        for (const auto& entry : fs::directory_iterator(input)) {
            if (entry.is_regular_file()) files.push_back(entry.path());
        }
        sort(files.begin(), files.end());
    } else {
        files.push_back(input);
    }

    ofstream csv;
    if (argc == 4) {
        csv.open(argv[3]);
        if (!csv) {
            cerr << "Cannot write '" << argv[3] << "'\n";
            return 1;
        }
        csv << "image,pixels,threads_requested,threads_used,sequential_ms,openmp_ms,"
               "speedup,efficiency,seq_histogram_ms,omp_histogram_ms,seq_cdf_lut_ms,"
               "omp_cdf_lut_ms,seq_transform_ms,omp_transform_ms,identical\n";
    }

    const vector<int> counts = threadCounts();
    cout << fixed << setprecision(3)
         << "Sequential vs OpenMP: median of " << repetitions
         << " runs, algorithm only (histogram + CDF/LUT + transform, no I/O)\n"
         << "OpenMP default: " << omp_get_max_threads() << " threads\n\n";

    // Sums over all images, per thread count, for the summary.
    double sequentialSum = 0;
    map<int, double> openmpSum;
    bool allIdentical = true;

    for (const auto& file : files) {
        Image image;
        try {
            image = loadImage(file.string());
        } catch (const exception& e) {
            cerr << "Skipping " << file.string() << ": " << e.what() << "\n";
            continue;
        }
        const size_t pixels = image.pixels.size();
        cout << "Image:      " << file.filename().string() << " (" << image.width << " x "
             << image.height << ", " << pixels << " pixels)\n";

        Image reference;
        const Measurement seq = measure(repetitions, [&](StageTimes& t) {
            return equalizeSequential(image, t);
        }, reference);
        sequentialSum += seq.totalMs;
        cout << "  Sequential           " << setw(9) << seq.totalMs << " ms   (histogram "
             << seq.histogramMs << ", CDF + LUT " << seq.cdfLutMs << ", transform "
             << seq.transformMs << ")\n";

        for (int threads : counts) {
            const int used = openmpThreadCount(pixels, threads);
            Image output;
            const Measurement omp = measure(repetitions, [&](StageTimes& t) {
                return equalizeOpenMP(image, threads, t);
            }, output);
            const bool identical = output.pixels == reference.pixels;
            allIdentical = allIdentical && identical;
            const double speedup = seq.totalMs / omp.totalMs;
            const double efficiency = speedup / used;
            openmpSum[threads] += omp.totalMs;

            cout << "  OpenMP " << setw(2) << threads << " threads"
                 << (used != threads ? " (" + to_string(used) + " used)" : string(10, ' '))
                 << setw(9) << omp.totalMs << " ms   speedup " << setprecision(2) << speedup
                 << "  efficiency " << efficiency << setprecision(3) << "  (histogram "
                 << omp.histogramMs << ", CDF + LUT " << omp.cdfLutMs << ", transform "
                 << omp.transformMs << ")" << (identical ? "" : "  OUTPUT DIFFERS") << "\n";
            if (csv) {
                csv << '"' << file.filename().string() << "\"," << pixels << ',' << threads
                    << ',' << used << ',' << seq.totalMs << ',' << omp.totalMs << ','
                    << speedup << ',' << efficiency << ',' << seq.histogramMs << ','
                    << omp.histogramMs << ',' << seq.cdfLutMs << ',' << omp.cdfLutMs << ','
                    << seq.transformMs << ',' << omp.transformMs << ','
                    << (identical ? "yes" : "no") << '\n';
            }
        }
        cout << "\n";
    }

    // Summary: total time over all images (sum of the per-image medians).
    cout << "================================================\n"
         << "Summary over " << files.size() << " image(s)\n"
         << "Threads   Time (ms)   Speedup   Efficiency\n"
         << "seq    " << setw(12) << sequentialSum << "      1.00         1.00\n";
    for (int threads : counts) {
        const double speedup = sequentialSum / openmpSum[threads];
        cout << setw(3) << threads << "    " << setw(12) << openmpSum[threads] << "   "
             << setprecision(2) << setw(7) << speedup << "   " << setw(10)
             << speedup / threads << setprecision(3) << "\n";
    }
    cout << "Outputs identical to sequential: " << (allIdentical ? "yes" : "NO") << "\n";
    return allIdentical ? 0 : 1;
}
