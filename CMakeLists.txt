cmake_minimum_required(VERSION 3.17)

project(ZipViews LANGUAGES CXX VERSION 0.0.1)

enable_testing()

include(FetchContent)
include(CTest)

# Find clang-tidy and clang-format
find_program(CLANG_TIDY_EXE NAMES clang-tidy)
find_program(CLANG_FORMAT_EXE NAMES clang-format)

# Set variables
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_VERBOSE_MAKEFILE ON)

if (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
	set(PROJECT_COMPILE_OPTIONS -pedantic -Werror -Wall -Wextra -Wconversion -Wshadow -Wunused -Woverloaded-virtual -Wnon-virtual-dtor -Wold-style-cast -Wduplicated-cond -Wduplicated-branches -Wlogical-op -Wnull-dereference -Wuseless-cast -Wdouble-promotion)
elseif (CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
  set(PROJECT_COMPILE_OPTIONS -Werror -Weverything -Wno-c++98-compat -Wno-c++98-compat-pedantic -Wno-c++-compat -Wno-padded)
elseif (CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
  set(PROJECT_COMPILE_OPTIONS /W4 /WX)
endif()

# Include directories
include_directories(${CMAKE_SOURCE_DIR}/include)

# Build options
option(ZIP_VIEW_BUILD_TESTS "Build zip_view tests" ON)
option(ZIP_VIEW_BUILD_EXAMPLES "Build zip_view examples" ON)
option(ZIP_VIEW_BUILD_BENCHMARKS "Build zip_view benchmarks" OFF)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  option(ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
endif()

# Add subdirectories
if(ZIP_VIEW_BUILD_TESTS)
  add_subdirectory(tests)
endif()
if(ZIP_VIEW_BUILD_EXAMPLES)
  add_subdirectory(examples)
endif()
if(ZIP_VIEW_BUILD_BENCHMARKS)
  add_subdirectory(benchmarks)
endif()

# Add clang-format target
if(CLANG_FORMAT_EXE)
  file(GLOB_RECURSE ALL_CXX_SOURCE_FILES
    "${CMAKE_SOURCE_DIR}/include/*.hpp"
    "${CMAKE_SOURCE_DIR}/examples/*.cpp"
    "${CMAKE_SOURCE_DIR}/tests/*.cpp"
    "${CMAKE_SOURCE_DIR}/benchmarks/*.cpp"
  )
  add_custom_target(
    clang-format
    COMMAND ${CLANG_FORMAT_EXE} -i ${ALL_CXX_SOURCE_FILES}
    COMMENT "Running clang-format on source files"
  )
endif()

# Apply sanitizer flags to our own targets only, so the flags reach both
# compilation and linking and third-party FetchContent targets stay untouched.
if(ENABLE_SANITIZERS AND (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang"))
  foreach(ZIP_VIEW_SANITIZER_TARGET IN ITEMS ZipViewTests ZipViewCxx11Smoke ZipViewExamples ZipViewBenchmark)
    if(TARGET ${ZIP_VIEW_SANITIZER_TARGET})
      target_compile_options(${ZIP_VIEW_SANITIZER_TARGET} PRIVATE
        -fsanitize=address,undefined -fno-omit-frame-pointer)
      target_link_options(${ZIP_VIEW_SANITIZER_TARGET} PRIVATE
        -fsanitize=address,undefined)
    endif()
  endforeach()
endif()
