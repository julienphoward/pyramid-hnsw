cmake_minimum_required(VERSION 3.10)
project(PyramidSearch)

set(CMAKE_CXX_STANDARD 17)

# Add FAISS dependency
add_subdirectory(deps/faiss)
include_directories(deps/faiss)

# Create executable
add_executable(pyramid_search src/main.cpp)
target_link_libraries(pyramid_search PRIVATE faiss)

