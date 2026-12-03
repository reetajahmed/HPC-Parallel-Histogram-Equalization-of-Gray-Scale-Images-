#include <iostream>

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "Usage: " << argv[0] << " <image>\n";
        return 1;
    }
    // TODO: load, equalizeSequential, save to output/sequential/
    std::cerr << "sequential: not implemented yet\n";
    return 3;
}
