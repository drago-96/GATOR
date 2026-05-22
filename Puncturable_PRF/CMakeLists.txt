cmake_minimum_required(VERSION 3.17)
project(Puncturable_PRF LANGUAGES C CXX)

# Use C++17 (needed for std::optional)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(OpenSSL REQUIRED)
set(PYBIND11_FINDPYTHON ON)
find_package(Python COMPONENTS Interpreter Development.Module REQUIRED)
find_package(pybind11 CONFIG REQUIRED)

add_library(pprf_core OBJECT
    pprf.cpp
    GGMTree.cpp
    Utils.c
)

set_target_properties(pprf_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(pprf_core PUBLIC OpenSSL::Crypto pybind11::pybind11)

# Your demo executable
add_executable(main
    main.cpp
    $<TARGET_OBJECTS:pprf_core>
)

target_link_libraries(main PRIVATE OpenSSL::Crypto)

# Python extension module (import as pprf_native)
pybind11_add_module(pprf_native
    pprf_pybind.cpp
    $<TARGET_OBJECTS:pprf_core>
)

target_link_libraries(pprf_native PRIVATE OpenSSL::Crypto)
