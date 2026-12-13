// Usage: test_openmp [image-or-folder]
// Without an argument, tests synthetic images only. With one, also checks
// that OpenMP and sequential give identical pixels on those real images.
#include <iostream>

#ifndef PHE_HAVE_OPENMP
// OpenMP was not found by CMake: exit code 77 makes CTest report "Skipped".
int main() {
    std::cout << "test_openmp: built without OpenMP\n";
    return 77;
}
#else

#include <omp.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <random>
#include <string>
#include <vector>

#include "common/equalization.h"
#include "common/histogram.h"
#include "common/image_io.h"
#include "openmp/openmp.h"
#include "sequential/sequential.h"

namespace fs = std::filesystem;
using namespace phe;

namespace {

int failures = 0;
int checks = 0;

void check(bool condition, const std::string& what) {
    ++checks;
    if (!condition) {
        std::cout << "  FAIL: " << what << '\n';
        ++failures;
    }
}

// Thread counts to test: odd counts, more threads than cores, and more
// threads than pixels for the tiny images.
const std::vector<int> kThreadCounts = {1, 2, 3, 4, 7, 8, 16};

// Independent reference, written from docs/algorithm.md without the shared
// helpers, so a bug in them would not hide a bug here.
Histogram referenceHistogram(const std::vector<unsigned char>& pixels) {
    Histogram h{};
    for (unsigned char p : pixels) ++h[p];
    return h;
}

std::vector<unsigned char> referenceEqualize(const std::vector<unsigned char>& pixels) {
    const Histogram h = referenceHistogram(pixels);
    unsigned char lut[256];
    std::uint64_t cdf = 0;
    for (int i = 0; i < 256; ++i) {
        cdf += h[i];
        lut[i] = static_cast<unsigned char>(cdf * 255 / pixels.size());
    }
    std::vector<unsigned char> out(pixels.size());
    for (std::size_t i = 0; i < pixels.size(); ++i) out[i] = lut[pixels[i]];
    return out;
}

template <typename Generator>
Image makeImage(int width, int height, Generator pixelAt) {
    Image image;
    image.width = width;
    image.height = height;
    image.pixels.resize(static_cast<std::size_t>(width) * height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            image.pixels[static_cast<std::size_t>(y) * width + x] =
                static_cast<unsigned char>(pixelAt(x, y));
        }
    }
    return image;
}

// Every check of the task list, for one image at every thread count.
void testImage(const std::string& name, const Image& input) {
    std::cout << name << " (" << input.width << " x " << input.height << ", "
              << input.pixels.size() << " pixels)\n";
    const std::size_t n = input.pixels.size();
    const Histogram expectedHistogram = referenceHistogram(input.pixels);
    const std::vector<unsigned char> expected = referenceEqualize(input.pixels);

    StageTimes times;
    const Image sequential = equalizeSequential(input, times);
    check(sequential.pixels == expected, name + ": sequential matches the reference");

    for (int threads : kThreadCounts) {
        const std::string tag = name + ", " + std::to_string(threads) + " threads: ";

        // Stage 1: the parallel histogram has the right count in every bin,
        // and the counts add up to the number of pixels.
        const Histogram histogram = histogramOpenMP(input.pixels, threads);
        check(histogram == expectedHistogram, tag + "histogram bins");
        std::uint64_t sum = 0;
        for (std::uint64_t c : histogram) sum += c;
        check(sum == n, tag + "histogram total == pixel count");

        // Stage 2: the parallel LUT equals the shared sequential buildLut().
        const Cdf cdf = computeCdf(histogram);
        check(lutOpenMP(cdf, n, threads) == buildLut(cdf, n), tag + "LUT");

        // Whole algorithm: same dimensions and identical pixels.
        const Image output = equalizeOpenMP(input, threads, times);
        check(output.width == input.width && output.height == input.height &&
                  output.channels == 1 && output.pixels.size() == n,
              tag + "output dimensions");
        // Values are unsigned char, so always in [0, 255]; the brightest
        // intensity present must map to exactly 255 (CDF = N there).
        check(*std::max_element(output.pixels.begin(), output.pixels.end()) == 255,
              tag + "brightest pixel becomes 255");
        check(output.pixels == sequential.pixels, tag + "identical to sequential");
    }
}

// A race in the histogram would show up as counts that change between runs.
void testRepeatability() {
    std::cout << "repeatability (8 threads, 50 runs)\n";
    std::mt19937 rng(7);
    std::uniform_int_distribution<int> value(0, 255);
    const Image input = makeImage(1920, 1080, [&](int, int) {
        return static_cast<unsigned char>(value(rng));
    });
    const Histogram expected = referenceHistogram(input.pixels);
    StageTimes times;
    const Image first = equalizeOpenMP(input, 8, times);
    for (int run = 0; run < 50; ++run) {
        check(histogramOpenMP(input.pixels, 8) == expected, "histogram run " + std::to_string(run));
        check(equalizeOpenMP(input, 8, times).pixels == first.pixels,
              "output run " + std::to_string(run));
    }
}

void testThreadCount() {
    std::cout << "thread count for small images\n";
    check(openmpThreadCount(1, 8) == 1, "1 pixel -> 1 thread");
    check(openmpThreadCount(kMinPixelsPerThread * 3, 8) == 3, "3 blocks -> 3 threads");
    check(openmpThreadCount(kMinPixelsPerThread * 100, 8) == 8, "large -> requested");
    check(openmpThreadCount(kMinPixelsPerThread * 100, 0) == 1, "0 requested -> 1");
}

void testSynthetic() {
    std::mt19937 rng(42);

    // The 4 x 4 example from the project description (intensities 1..8).
    const unsigned char example[16] = {3, 2, 4, 5, 7, 7, 8, 2, 3, 1, 2, 3, 5, 4, 6, 7};
    testImage("pdf example", makeImage(4, 4, [&](int x, int y) { return example[y * 4 + x]; }));

    // Degenerate shapes.
    testImage("single pixel", makeImage(1, 1, [](int, int) { return 77; }));
    testImage("one row", makeImage(1000, 1, [](int x, int) { return x % 256; }));
    testImage("one column", makeImage(1, 999, [](int, int y) { return (y * 7) % 256; }));

    // Constant images: one intensity, CDF jumps from 0 to N; all become 255.
    for (int v : {0, 128, 255}) {
        testImage("constant " + std::to_string(v),
                  makeImage(640, 480, [v](int, int) { return static_cast<unsigned char>(v); }));
    }
    // Only black and white.
    testImage("two levels", makeImage(513, 257, [](int x, int y) {
        return static_cast<unsigned char>(((x / 16 + y / 16) % 2) * 255);
    }));

    // Low contrast: values in 100..110 only, odd dimensions.
    std::uniform_int_distribution<int> narrow(100, 110);
    testImage("low contrast", makeImage(1501, 999, [&](int, int) {
        return static_cast<unsigned char>(narrow(rng));
    }));
    // Dark image: values skewed towards 0.
    std::geometric_distribution<int> dark(0.05);
    testImage("dark", makeImage(1200, 801, [&](int, int) {
        return static_cast<unsigned char>(std::min(dark(rng), 255));
    }));
    // Wide distribution: all 256 values, uniformly.
    std::uniform_int_distribution<int> wide(0, 255);
    testImage("wide random", makeImage(2001, 1003, [&](int, int) {
        return static_cast<unsigned char>(wide(rng));
    }));
    // Smooth gradient.
    testImage("gradient", makeImage(1024, 768, [](int x, int y) {
        return static_cast<unsigned char>((x + y) * 255 / (1023 + 767));
    }));
    // Large image (12 Mpixels), like the photos in the dataset.
    testImage("large", makeImage(4000, 3000, [&](int x, int y) {
        return static_cast<unsigned char>((x / 16 + y / 12 + wide(rng) % 32) % 256);
    }));
}

void testFiles(const fs::path& input) {
    std::vector<fs::path> files;
    if (fs::is_directory(input)) {
        for (const auto& entry : fs::recursive_directory_iterator(input)) {
            if (entry.is_regular_file()) files.push_back(entry.path());
        }
        std::sort(files.begin(), files.end());
    } else {
        files.push_back(input);
    }
    check(!files.empty(), "no images found in " + input.string());
    for (const auto& file : files) {
        try {
            testImage(file.filename().string(), loadImage(file.string()));
        } catch (const std::exception& error) {
            check(false, file.string() + ": " + error.what());
        }
    }
}

}  // namespace

int main(int argc, char** argv) {
    std::cout << "OpenMP " << _OPENMP << ", up to " << omp_get_max_threads()
              << " threads by default\n";
    testThreadCount();
    testSynthetic();
    testRepeatability();
    if (argc > 1) testFiles(argv[1]);

    std::cout << checks << " checks, " << failures << " failures\n";
    return failures == 0 ? 0 : 1;
}

#endif
