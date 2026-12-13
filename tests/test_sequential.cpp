// Usage: test_sequential [image-or-folder]
// Checks the shared CDF/LUT helpers against the worked example of the project
// description, then the sequential version against an independent reference
// on synthetic images. With an argument, also on those real images.
#include <algorithm>
#include <cstdint>
#include <exception>
#include <iostream>
#include <string>

#include "common/equalization.h"
#include "common/histogram.h"
#include "common/image_io.h"
#include "sequential/sequential.h"
#include "test_helpers.h"

using namespace phe;
using test::check;

namespace {

// The 4 x 4 example of the project description, intensities 1..8, scaled to
// maxValue 20 as in the description:
//   value:  1  2  3  4  5  6  7  8
//   H:      1  3  3  2  2  1  3  1
//   CDF:    1  4  7  9 11 12 15 16
//   LUT = floor(CDF * 20 / 16):  1  5  8 11 13 15 18 20
void testWorkedExample() {
    std::cout << "worked example (CDF and LUT)\n";
    const unsigned char pixels[16] = {3, 2, 4, 5, 7, 7, 8, 2, 3, 1, 2, 3, 5, 4, 6, 7};
    Histogram h{};
    for (unsigned char p : pixels) ++h[p];

    const Cdf cdf = computeCdf(h);
    const std::uint64_t expectedCdf[9] = {0, 1, 4, 7, 9, 11, 12, 15, 16};
    for (int i = 0; i <= 8; ++i) {
        check(cdf[i] == expectedCdf[i], "CDF(" + std::to_string(i) + ")");
    }
    check(cdf[255] == 16, "CDF(255) == N");

    const Lut lut = buildLut(cdf, 16, 20);
    const unsigned char expectedLut[9] = {0, 1, 5, 8, 11, 13, 15, 18, 20};
    for (int i = 0; i <= 8; ++i) {
        check(lut[i] == expectedLut[i], "LUT(" + std::to_string(i) + ") with maxValue 20");
    }
}

void testImage(const std::string& name, const Image& input) {
    std::cout << name << " (" << input.width << " x " << input.height << ")\n";
    StageTimes times;
    const Image output = equalizeSequential(input, times);

    check(output.width == input.width && output.height == input.height &&
              output.channels == 1 && output.pixels.size() == input.pixels.size(),
          name + ": output dimensions");
    check(output.pixels == test::referenceEqualize(input.pixels), name + ": matches the reference");
    // The brightest intensity present has CDF = N, so it becomes 255.
    check(*std::max_element(output.pixels.begin(), output.pixels.end()) == 255,
          name + ": brightest pixel becomes 255");
    // Equalization keeps the order of intensities: a brighter input pixel is
    // never mapped darker (the LUT is non-decreasing).
    int mapped[256];
    std::fill(mapped, mapped + 256, -1);
    for (std::size_t i = 0; i < input.pixels.size(); ++i) mapped[input.pixels[i]] = output.pixels[i];
    int last = 0;
    bool ordered = true;
    for (int v = 0; v < 256; ++v) {
        if (mapped[v] < 0) continue;
        ordered = ordered && mapped[v] >= last;
        last = mapped[v];
    }
    check(ordered, name + ": intensity order kept");
    check(times.histogramMs >= 0 && times.cdfLutMs >= 0 && times.transformMs >= 0,
          name + ": stage times filled");
    check(times.scatterMs == 0 && times.gatherMs == 0, name + ": no communication time");
}

void testEmptyImage() {
    std::cout << "empty image\n";
    StageTimes times;
    bool threw = false;
    try {
        equalizeSequential(Image{}, times);
    } catch (const std::exception&) {
        threw = true;
    }
    check(threw, "an image with no pixels throws instead of dividing by 0");
}

}  // namespace

int main(int argc, char** argv) {
    testWorkedExample();
    for (const auto& [name, image] : test::syntheticImages()) testImage(name, image);
    testEmptyImage();
    if (argc > 1) {
        const auto files = test::listImages(argv[1]);
        check(!files.empty(), std::string("no images found in ") + argv[1]);
        for (const auto& file : files) {
            try {
                testImage(file.filename().string(), loadImage(file.string()));
            } catch (const std::exception& error) {
                check(false, file.string() + ": " + error.what());
            }
        }
    }
    std::cout << test::checks << " checks, " << test::failures << " failures\n";
    return test::failures == 0 ? 0 : 1;
}
