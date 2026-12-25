cmake_minimum_required(VERSION 3.14)
project(qbuem_json VERSION 2.0.1 LANGUAGES CXX)

# On only if this is the project itself, not a part of another one.
if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
    set(QBUEM_JSON_TOP_LEVEL ON)
else()
    set(QBUEM_JSON_TOP_LEVEL OFF)
endif()
option(QBUEM_JSON_BUILD_TESTS      "Build tests" ${QBUEM_JSON_TOP_LEVEL})
option(QBUEM_JSON_BUILD_BENCHMARKS "Build benchmarks" ${QBUEM_JSON_TOP_LEVEL})
option(QBUEM_JSON_BUILD_FUZZ       "Build libFuzzer fuzz targets (requires Clang)" OFF)

# Library Target
add_library(qbuem_json INTERFACE)
add_library(qbuem_json::qbuem_json ALIAS qbuem_json)

# Include Directories
target_include_directories(qbuem_json INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

# Compile Features
target_compile_features(qbuem_json INTERFACE cxx_std_20)

# Install Rules
include(GNUInstallDirs)
install(TARGETS qbuem_json
    EXPORT qbuem_jsonTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

# Export Configuration
install(EXPORT qbuem_jsonTargets
    FILE qbuem_jsonTargets.cmake
    NAMESPACE qbuem_json::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/qbuem_json
)

include(FetchContent)

# Shared dependencies for tests, benchmarks, and fuzzing
if(QBUEM_JSON_BUILD_TESTS OR QBUEM_JSON_BUILD_BENCHMARKS OR QBUEM_JSON_BUILD_FUZZ)
    FetchContent_Declare(
        nlohmann_json
        URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
    )
    FetchContent_MakeAvailable(nlohmann_json)
endif()

include(CMakePackageConfigHelpers)
write_basic_package_version_file(
    "qbuem_jsonConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

# Generate the package config so `find_package(qbuem_json CONFIG)` works downstream.
configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/qbuem_jsonConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/qbuem_jsonConfig.cmake"
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/qbuem_json
)

install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/qbuem_jsonConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/qbuem_jsonConfigVersion.cmake"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/qbuem_json
)

# Tests (Optional)
if(QBUEM_JSON_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# Benchmarks (Optional)
if(QBUEM_JSON_BUILD_BENCHMARKS)
    add_subdirectory(benchmarks)
endif()

# Fuzz targets (Optional – requires Clang + libclang-rt-dev)
if(QBUEM_JSON_BUILD_FUZZ)
    add_subdirectory(fuzz)
endif()
