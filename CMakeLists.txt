cmake_minimum_required(VERSION 3.20)
project(hutter_lab VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(HLAB_NATIVE "Optimise for the build machine (-march=native); off for reproducible binaries" OFF)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  add_compile_options(-Wall -Wextra -Wno-parentheses)
  set(CMAKE_CXX_FLAGS_RELEASE "-O2")
  if(HLAB_NATIVE)
    add_compile_options(-march=native)
  endif()
elseif(MSVC)
  add_compile_options(/W4 /permissive-)
endif()

# ---- core library (production code: everything a compressor/decompressor may depend on) ----
add_library(hlab_core STATIC
  src/core/common.cpp
  src/transforms/registry.cpp
  src/transforms/case_transform.cpp
  src/transforms/punct_transform.cpp
  src/transforms/sentence_transform.cpp
  src/transforms/dict_transform.cpp
  src/transforms/space_transform.cpp
  src/entropy/huffman.cpp
  src/compressors/codec.cpp
  src/compressors/cm.cpp
)
target_include_directories(hlab_core PUBLIC src)
if(WIN32)
  target_link_libraries(hlab_core PUBLIC psapi)
endif()

# Fully static executables on MinGW so they run without MinGW runtime DLLs.
if(MINGW)
  set(HLAB_STATIC_LINK -static -static-libgcc -static-libstdc++)
endif()

add_executable(hlab src/tools/hlab_main.cpp)
target_link_libraries(hlab PRIVATE hlab_core)
target_link_options(hlab PRIVATE ${HLAB_STATIC_LINK})

# ---- tests --------------------------------------------------------------------------------
enable_testing()
add_executable(hlab_tests
  tests/test_main.cpp
  tests/unit/test_core.cpp
  tests/unit/test_transforms.cpp
  tests/property/test_roundtrip.cpp
  tests/fuzz/test_fuzz.cpp
  tests/integration/test_datasets.cpp
)
target_link_libraries(hlab_tests PRIVATE hlab_core)
target_link_options(hlab_tests PRIVATE ${HLAB_STATIC_LINK})
target_compile_definitions(hlab_tests PRIVATE HLAB_DATA_DIR="${CMAKE_SOURCE_DIR}/benchmarks/datasets")
add_test(NAME hlab_tests COMMAND hlab_tests)
