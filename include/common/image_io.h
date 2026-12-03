#pragma once

#include <string>
#include <vector>

namespace phe {

// 8-bit grayscale image. Pixels are row-major: pixels[y * width + x].
struct Image {
    int width = 0;
    int height = 0;
    int channels = 1;  // always 1 after loadImage()
    std::vector<unsigned char> pixels;
};

// Loads an image as one 8-bit channel. Throws std::runtime_error on failure.
Image loadImage(const std::string& path);

// Saves a one-channel image. Throws std::runtime_error on failure.
// Use a lossless format: JPEG would alter the equalized pixels.
void saveImage(const std::string& path, const Image& image);

}  // namespace phe
