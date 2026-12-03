#include "common/image_io.h"

#include <stdexcept>

namespace phe {

// TODO: implement with the image library chosen for the final dataset.
Image loadImage(const std::string&) {
    throw std::runtime_error("loadImage: not implemented");
}

void saveImage(const std::string&, const Image&) {
    throw std::runtime_error("saveImage: not implemented");
}

}  // namespace phe
