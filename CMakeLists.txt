cmake_minimum_required(VERSION 3.10)
project(PyramidSearch)

set(CMAKE_CXX_STANDARD 17)

# Disable CUDA for FAISS
set(FAISS_ENABLE_GPU OFF)
add_definitions(-DFAISS_ENABLE_GPU=OFF)

set(BLAS_LIBRARIES "/usr/lib/x86_64-linux-gnu/libopenblas.so")
set(BLAS_FOUND TRUE)

# Add FAISS dependency
add_subdirectory(deps/faiss)
include_directories(deps/faiss)

# Create executable
add_executable(pyramid_search src/main.cpp)
target_link_libraries(pyramid_search PRIVATE faiss)

