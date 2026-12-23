# Comparison with other libraries, independent of the main build:
#
#   cmake -S benchmarks/compare -B build-compare -DCMAKE_BUILD_TYPE=Release
#   cmake --build build-compare --parallel
#   ./build-compare/compare            # Markdown on stdout
#
# Every library is a pinned release and gets the same compiler flags. Update the pins
# before you publish numbers.
cmake_minimum_required(VERSION 3.14)
project(qbuem_json_compare LANGUAGES C CXX)
include(FetchContent)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_CXX_STANDARD 23) # Glaze needs it; qbuem-json itself is C++20
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(COMPARE_ARCH "native" CACHE STRING "-march (x86) / -mcpu (Arm) for all libraries; empty: compiler default")
set(CMAKE_C_FLAGS_RELEASE "-O3 -DNDEBUG")
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -DNDEBUG")
if(COMPARE_ARCH)
  if(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|amd64|AMD64")
    add_compile_options(-march=${COMPARE_ARCH})
  else()
    add_compile_options(-mcpu=${COMPARE_ARCH})
  endif()
endif()

macro(fetch name repo tag)
  # The missing SOURCE_SUBDIR keeps FetchContent from running the project's own build.
  FetchContent_Declare(${name} GIT_REPOSITORY https://github.com/${repo}.git GIT_TAG ${tag}
                       GIT_SHALLOW ON SOURCE_SUBDIR none)
  FetchContent_MakeAvailable(${name})
  list(APPEND VERSIONS "${name} ${tag}")
endmacro()
fetch(yyjson ibireme/yyjson 0.13.0)
fetch(simdjson simdjson/simdjson v5.5.0)
fetch(glaze stephenberry/glaze v9.1.0)
fetch(nlohmann nlohmann/json v3.12.0)
# RapidJSON's last release is from 2016; everyone uses master.
FetchContent_Declare(rapidjson GIT_REPOSITORY https://github.com/Tencent/rapidjson.git
                     GIT_TAG 24b5e7a8b27f42fa16b96fc70aade9106cf7102f SOURCE_SUBDIR none)
FetchContent_MakeAvailable(rapidjson)
list(APPEND VERSIONS "rapidjson master@24b5e7a")

foreach(file twitter citm_catalog canada)
  set(to ${CMAKE_BINARY_DIR}/${file}.json)
  if(NOT EXISTS ${to})
    file(DOWNLOAD https://raw.githubusercontent.com/simdjson/simdjson-data/master/jsonexamples/${file}.json
         ${to} STATUS status)
    list(GET status 0 code)
    if(code)
      file(REMOVE ${to})
      message(FATAL_ERROR "Download of ${file}.json failed: ${status}")
    endif()
  endif()
endforeach()

add_executable(compare compare.cpp ${yyjson_SOURCE_DIR}/src/yyjson.c
                       ${simdjson_SOURCE_DIR}/singleheader/simdjson.cpp)
target_include_directories(compare PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../include)
target_include_directories(compare SYSTEM PRIVATE
  ${yyjson_SOURCE_DIR}/src ${simdjson_SOURCE_DIR}/singleheader ${glaze_SOURCE_DIR}/include
  ${nlohmann_SOURCE_DIR}/single_include ${rapidjson_SOURCE_DIR}/include)
string(REPLACE ";" ", " VERSIONS "${VERSIONS}")
target_compile_definitions(compare PRIVATE COMPARE_DATA_DIR="${CMAKE_BINARY_DIR}"
  COMPARE_VERSIONS="${VERSIONS}" COMPARE_FLAGS="-O3, arch: ${COMPARE_ARCH}")
