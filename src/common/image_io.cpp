#include "common/image_io.h"

#include <cctype>
#include <cstddef>
#include <memory>
#include <stdexcept>

// The stb implementation is compiled only in this file.
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4505 4996)
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include "stb/stb_image.h"
#include "stb/stb_image_write.h"
#if defined(_MSC_VER)
#pragma warning(pop)
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace phe {
namespace {

bool hasExtension(const std::string& path, const std::string& extension) {
    if (path.size() < extension.size()) return false;
    const std::size_t offset = path.size() - extension.size();
    for (std::size_t i = 0; i < extension.size(); ++i) {
        const auto c = static_cast<unsigned char>(path[offset + i]);
        if (std::tolower(c) != extension[i]) return false;
    }
    return true;
}

}  // namespace

Image loadImage(const std::string& path) {
    Image image;
    int fileChannels = 0;
    // The last argument asks stb for a single channel.
    std::unique_ptr<stbi_uc, void (*)(void*)> data(
        stbi_load(path.c_str(), &image.width, &image.height, &fileChannels, 1),
        stbi_image_free);
    if (!data) {
        throw std::runtime_error("Cannot load '" + path + "': " + stbi_failure_reason());
    }
    if (image.width <= 0 || image.height <= 0) {
        throw std::runtime_error("Invalid dimensions in '" + path + "'");
    }
    const std::size_t count =
        static_cast<std::size_t>(image.width) * static_cast<std::size_t>(image.height);
    image.pixels.assign(data.get(), data.get() + count);
    return image;
}

void saveImage(const std::string& path, const Image& image) {
    if (image.channels != 1 || image.width <= 0 || image.height <= 0 ||
        image.pixels.size() != static_cast<std::size_t>(image.width) *
                                   static_cast<std::size_t>(image.height)) {
        throw std::runtime_error("Cannot save '" + path + "': invalid image");
    }

    int ok = 0;
    if (hasExtension(path, ".png")) {
        ok = stbi_write_png(path.c_str(), image.width, image.height, 1,
                            image.pixels.data(), image.width);
    } else if (hasExtension(path, ".bmp")) {
        ok = stbi_write_bmp(path.c_str(), image.width, image.height, 1,
                            image.pixels.data());
    } else {
        throw std::runtime_error("Cannot save '" + path + "': use .png or .bmp (lossless)");
    }
    if (!ok) {
        throw std::runtime_error("Cannot write '" + path + "' (does the folder exist?)");
    }
}

}  // namespace phe
