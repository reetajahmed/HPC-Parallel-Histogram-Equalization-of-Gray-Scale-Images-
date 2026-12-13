#pragma once

// Shared by test_sequential, test_mpi and test_correctness: a check counter,
// an independent reference implementation, synthetic test images and the
// list of dataset images.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "common/histogram.h"
#include "common/image_io.h"

namespace test {

inline int failures = 0;
inline int checks = 0;

inline void check(bool condition, const std::string& what) {
    ++checks;
    if (!condition) {
        std::cout << "  FAIL: " << what << '\n';
        ++failures;
    }
}

// Independent reference, written from docs/algorithm.md without the shared
// helpers (computeCdf, buildLut), so a bug in them cannot hide here.
inline phe::Histogram referenceHistogram(const std::vector<unsigned char>& pixels) {
    phe::Histogram h{};
    for (unsigned char p : pixels) ++h[p];
    return h;
}

inline std::vector<unsigned char> referenceEqualize(const std::vector<unsigned char>& pixels) {
    const phe::Histogram h = referenceHistogram(pixels);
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
phe::Image makeImage(int width, int height, Generator pixelAt) {
    phe::Image image;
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

// Edge cases and typical images. Several pixel counts are not divisible by
// common process counts (and 1 x 1 has fewer pixels than processes), so the
// MPI tests also cover uneven distributions and ranks with no pixels.
inline std::vector<std::pair<std::string, phe::Image>> syntheticImages() {
    std::vector<std::pair<std::string, phe::Image>> images;
    std::mt19937 rng(42);

    // The 4 x 4 example from the project description (intensities 1..8).
    const unsigned char example[16] = {3, 2, 4, 5, 7, 7, 8, 2, 3, 1, 2, 3, 5, 4, 6, 7};
    images.emplace_back("pdf example", makeImage(4, 4, [&](int x, int y) { return example[y * 4 + x]; }));
    images.emplace_back("single pixel", makeImage(1, 1, [](int, int) { return 77; }));
    images.emplace_back("one row", makeImage(1000, 1, [](int x, int) { return x % 256; }));
    images.emplace_back("one column", makeImage(1, 999, [](int, int y) { return (y * 7) % 256; }));
    for (int v : {0, 128, 255}) {
        images.emplace_back("constant " + std::to_string(v),
                            makeImage(640, 480, [v](int, int) { return v; }));
    }
    images.emplace_back("two levels", makeImage(513, 257, [](int x, int y) {
        return ((x / 16 + y / 16) % 2) * 255;
    }));
    std::uniform_int_distribution<int> narrow(100, 110);
    images.emplace_back("low contrast", makeImage(1501, 999, [&](int, int) { return narrow(rng); }));
    std::geometric_distribution<int> dark(0.05);
    images.emplace_back("dark", makeImage(1200, 801, [&](int, int) { return std::min(dark(rng), 255); }));
    std::uniform_int_distribution<int> wide(0, 255);
    // 1009 x 997: both prime, so the pixel count divides by no process count.
    images.emplace_back("wide random", makeImage(1009, 997, [&](int, int) { return wide(rng); }));
    images.emplace_back("gradient", makeImage(1024, 768, [](int x, int y) {
        return (x + y) * 255 / (1023 + 767);
    }));
    return images;
}

// Image files in a folder (sorted), or the file itself.
inline std::vector<std::filesystem::path> listImages(const std::filesystem::path& input) {
    std::vector<std::filesystem::path> files;
    if (std::filesystem::is_directory(input)) {
        for (const auto& entry : std::filesystem::directory_iterator(input)) {
            if (entry.is_regular_file()) files.push_back(entry.path());
        }
        std::sort(files.begin(), files.end());
    } else if (std::filesystem::is_regular_file(input)) {
        files.push_back(input);
    }
    return files;
}

}  // namespace test
