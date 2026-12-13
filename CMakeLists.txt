cmake_minimum_required(VERSION 3.14)
project(ParallelHistogramEqualization LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

get_property(is_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT is_multi_config AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(PHE_BUILD_OPENMP "Build the OpenMP version (if available)" ON)
option(PHE_BUILD_MPI "Build the MPI version (if available)" ON)
option(PHE_BUILD_TESTS "Build the tests" ON)

# Executables land in <build>/ (or <build>/<config>/ with Visual Studio).
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

if(MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra)
endif()

add_library(phe_common STATIC
    src/common/image_io.cpp
    src/common/histogram.cpp
    src/common/equalization.cpp
    src/common/timer.cpp)
# Do not add include/mpi or include/openmp here: see include/mpi/mpi.h.
target_include_directories(phe_common PUBLIC ${PROJECT_SOURCE_DIR}/include)
target_include_directories(phe_common SYSTEM PRIVATE ${PROJECT_SOURCE_DIR}/libraries)

# The *_impl libraries let the tests link an implementation without its main().
add_library(sequential_impl STATIC src/sequential/sequential.cpp)
target_link_libraries(sequential_impl PUBLIC phe_common)
add_executable(sequential src/sequential/main.cpp)
target_link_libraries(sequential PRIVATE sequential_impl)

if(PHE_BUILD_OPENMP)
    find_package(OpenMP COMPONENTS CXX)
    if(OpenMP_CXX_FOUND)
        add_library(openmp_impl STATIC src/openmp/openmp.cpp)
        target_link_libraries(openmp_impl PUBLIC phe_common OpenMP::OpenMP_CXX)
        add_executable(openmp src/openmp/main.cpp)
        target_link_libraries(openmp PRIVATE openmp_impl)
        # Sequential vs OpenMP timings on the same loaded image (no I/O).
        add_executable(benchmark_openmp src/openmp/benchmark.cpp)
        target_link_libraries(benchmark_openmp PRIVATE openmp_impl sequential_impl)
    else()
        message(WARNING "OpenMP not found: the 'openmp' target is disabled")
    endif()
endif()

if(PHE_BUILD_MPI)
    find_package(MPI COMPONENTS CXX)
    if(MPI_CXX_FOUND)
        add_library(mpi_impl STATIC src/mpi/mpi.cpp)
        target_link_libraries(mpi_impl PUBLIC phe_common MPI::MPI_CXX)
        add_executable(mpi src/mpi/main.cpp)
        target_link_libraries(mpi PRIVATE mpi_impl)
    else()
        message(WARNING "MPI not found: the 'mpi' target is disabled")
    endif()
endif()

if(PHE_BUILD_TESTS)
    enable_testing()
    foreach(name image_loading sequential openmp mpi correctness)
        add_executable(test_${name} tests/test_${name}.cpp)
        target_link_libraries(test_${name} PRIVATE phe_common)
        add_test(NAME ${name} COMMAND test_${name})
        set_tests_properties(${name} PROPERTIES SKIP_RETURN_CODE 77)
    endforeach()

    # This test also uses stb directly, to compare with the original channels.
    target_include_directories(test_image_loading SYSTEM PRIVATE ${PROJECT_SOURCE_DIR}/libraries)
    target_compile_definitions(test_image_loading PRIVATE
        PHE_DATASET_DIR="${PROJECT_SOURCE_DIR}/Grayscale images")

    # Compares OpenMP with sequential; reports Skipped when OpenMP is missing.
    if(TARGET openmp_impl)
        target_link_libraries(test_openmp PRIVATE openmp_impl sequential_impl)
        target_compile_definitions(test_openmp PRIVATE PHE_HAVE_OPENMP)
    endif()
endif()
