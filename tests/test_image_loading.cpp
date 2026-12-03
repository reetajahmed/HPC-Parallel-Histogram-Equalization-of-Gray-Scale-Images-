// Usage: test_image_loading [image-or-folder]   (default: the dataset folder)
#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "common/image_io.h"
#include "stb/stb_image.h"

namespace fs = std::filesystem;

namespace {

int failures = 0;

void check(bool condition, const std::string& what) {
    if (!condition) {
        std::cout << "  FAIL: " << what << '\n';
        ++failures;
    }
}

template <typename Function>
bool throws(Function function) {
    try {
        function();
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

void testFile(const fs::path& path) {
    std::cout << path.filename().string() << '\n';
    try {
        const phe::Image image = phe::loadImage(path.string());
        const std::size_t total = static_cast<std::size_t>(image.width) * image.height;

        // Decode again with the file's own channels to inspect its content.
        int width = 0, height = 0, channels = 0;
        stbi_uc* raw = stbi_load(path.string().c_str(), &width, &height, &channels, 0);
        std::cout << "  " << image.width << " x " << image.height << ", " << total
                  << " pixels, channels: " << channels << " in file, "
                  << image.channels << " loaded\n";
        check(raw != nullptr, "second decode");
        check(image.channels == 1 && image.pixels.size() == total, "one byte per pixel");
        check(width == image.width && height == image.height, "same dimensions");

        if (raw && image.pixels.size() == total) {
            std::size_t coloured = 0, different = 0;
            const int colours = channels >= 3 ? 3 : 1;
            for (std::size_t i = 0; i < total; ++i) {
                const stbi_uc* p = raw + i * channels;
                if (colours == 3 && (p[0] != p[1] || p[1] != p[2])) ++coloured;
                if (p[0] != image.pixels[i]) ++different;
            }
            check(coloured == 0, std::to_string(coloured) + " pixels are not gray");
            check(different == 0, std::to_string(different) + " pixels differ from the file");
        }
        stbi_image_free(raw);
    } catch (const std::exception& error) {
        check(false, error.what());
    }
}

void testRoundTrip(const std::string& path) {
    phe::Image image;
    image.width = 257;  // odd width exercises row padding
    image.height = 3;
    for (int i = 0; i < image.width * image.height; ++i) {
        image.pixels.push_back(static_cast<unsigned char>(i % 256));
    }
    try {
        phe::saveImage(path, image);
        const phe::Image loaded = phe::loadImage(path);
        check(loaded.width == image.width && loaded.height == image.height &&
                  loaded.pixels == image.pixels,
              "round trip " + path);
    } catch (const std::exception& error) {
        check(false, error.what());
    }
    std::remove(path.c_str());
}

void testErrors() {
    check(throws([] { phe::loadImage("does_not_exist.png"); }), "missing file must throw");

    const std::string corrupted = "test_corrupted_tmp.jpg";
    std::ofstream(corrupted) << "this is not an image";
    check(throws([&] { phe::loadImage(corrupted); }), "corrupted file must throw");
    std::remove(corrupted.c_str());

    phe::Image image;
    image.width = 2;
    image.height = 2;
    image.pixels = {0, 1, 2, 3};
    check(throws([&] { phe::saveImage("test_tmp.jpg", image); }), "JPEG output must throw");
    check(throws([&] { phe::saveImage("no_such_folder/a.png", image); }),
          "missing output folder must throw");
    image.pixels.pop_back();
    check(throws([&] { phe::saveImage("test_tmp.png", image); }), "wrong size must throw");
}

}  // namespace

int main(int argc, char** argv) {
    const fs::path input = argc > 1 ? argv[1] : PHE_DATASET_DIR;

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
    for (const auto& file : files) testFile(file);
    testRoundTrip("test_roundtrip_tmp.png");
    testRoundTrip("test_roundtrip_tmp.bmp");
    testErrors();

    std::cout << files.size() << " files tested, " << failures << " failures\n";
    return failures == 0 ? 0 : 1;
}
