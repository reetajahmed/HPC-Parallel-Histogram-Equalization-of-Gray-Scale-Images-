#include <omp.h>

#include <cstdlib>
#include <iostream>

int main(int argc, char** argv) {
    if (argc < 2 || argc > 3) {
        std::cerr << "Usage: " << argv[0] << " <image> [threads]\n";
        return 1;
    }
    const int threads = argc == 3 ? std::atoi(argv[2]) : omp_get_max_threads();
    if (threads < 1) {
        std::cerr << "threads must be a positive integer\n";
        return 1;
    }
    // TODO: load, equalizeOpenMP, save to output/openmp/
    std::cerr << "openmp (" << threads << " threads): not implemented yet\n";
    return 3;
}
