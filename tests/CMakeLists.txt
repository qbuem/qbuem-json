
# tests/CMakeLists.txt

include(FetchContent)
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
)
# For Windows: Prevent overriding the parent project's compiler/linker settings
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

include(GoogleTest)

# Removed fast_float dependency

# Sanitizer option: build tests with ASan + UBSan
option(QBUEM_JSON_SANITIZE
    "Build tests with AddressSanitizer + UBSan (requires Clang or GCC >= 4.8)" OFF)
option(QBUEM_JSON_SANITIZE_THREAD
    "Build tests with ThreadSanitizer (TSan) to detect data races" OFF)
option(QBUEM_JSON_SANITIZE_MEMORY
    "Build tests with MemorySanitizer (MSan) to detect uninitialized reads (Clang/Linux only)" OFF)

# GTest function (uses gtest_main)
function(add_qbuem_gtest name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE qbuem_json::qbuem_json gtest_main)
    target_compile_features(${name} PRIVATE cxx_std_20)

    if(QBUEM_JSON_SANITIZE)
        target_compile_options(${name} PRIVATE
            -O1 -g
            -fsanitize=address,undefined
            -fno-omit-frame-pointer
            -fno-sanitize-recover=all
        )
        target_link_options(${name} PRIVATE
            -fsanitize=address,undefined
        )
    elseif(QBUEM_JSON_SANITIZE_THREAD)
        target_compile_options(${name} PRIVATE
            -O1 -g -fsanitize=thread -fno-omit-frame-pointer
        )
        target_link_options(${name} PRIVATE -fsanitize=thread)
    elseif(QBUEM_JSON_SANITIZE_MEMORY)
        target_compile_options(${name} PRIVATE
            -O1 -g -fsanitize=memory -fsanitize-memory-track-origins -fPIE -fno-omit-frame-pointer
        )
        target_link_options(${name} PRIVATE -fsanitize=memory -pie)
    else()
        target_compile_options(${name} PRIVATE -O1 -g -Wall -Wextra)
    endif()

    # POST_BUILD discovers tests once at build time by running the binary on the
    # build host, which is deterministic and avoids running each binary twice
    # (once for discovery, once for execution) under PRE_TEST mode.
    gtest_discover_tests(${name} DISCOVERY_TIMEOUT 90 DISCOVERY_MODE POST_BUILD)
endfunction()

# ── Core correctness tests ─────────────────────────────────────────────────
add_qbuem_gtest(test_relaxed)
add_qbuem_gtest(test_compliance)
add_qbuem_gtest(test_unicode)
add_qbuem_gtest(test_raw_strings)
add_qbuem_gtest(test_relaxed_option)
add_qbuem_gtest(test_rfc_default)
# Replaces operator new, which the ThreadSanitizer runtime defines as well (and one thread is
# all it needs).
if(NOT QBUEM_JSON_SANITIZE_THREAD AND NOT CMAKE_CXX_FLAGS MATCHES "-fsanitize=thread")
    add_qbuem_gtest(test_out_of_memory)
endif()
add_qbuem_gtest(test_editing)
add_qbuem_gtest(test_documentation)
add_qbuem_gtest(test_threads)
add_qbuem_gtest(test_strict_number)
add_qbuem_gtest(test_control_char)
add_qbuem_gtest(test_comments)
add_qbuem_gtest(test_trailing_commas)
add_qbuem_gtest(test_utf8_validation)
add_qbuem_gtest(test_duplicate_keys)
add_qbuem_gtest(test_serializer)
add_qbuem_gtest(test_errors)
add_qbuem_gtest(test_cbor)
add_qbuem_gtest(test_enum)
add_qbuem_gtest(test_field_rename)
add_qbuem_gtest(test_ndjson)
add_qbuem_gtest(test_canonical)
add_qbuem_gtest(test_jsonpath)
add_qbuem_gtest(test_sax)
add_qbuem_gtest(test_diff)
add_qbuem_gtest(test_hostile)
add_qbuem_gtest(test_reflect)
# RFC conformance against official external suites (JSONPath CTS, JCS vectors).
# Skips unless QBUEM_JSONPATH_CTS / QBUEM_JCS_DIR point at fetched copies (CI job).
add_qbuem_gtest(test_rfc_conformance)
# JSONTestSuite conformance — skips unless QBUEM_JSONTESTSUITE_DIR points at a
# checkout of the corpus (CI clones it at a pinned commit; see conformance job).
add_qbuem_gtest(test_jsontestsuite)

# ── New: dom API type coverage and round-trip fidelity ────────────────────
add_qbuem_gtest(test_dom_types)
add_qbuem_gtest(test_dom_roundtrip)
add_qbuem_gtest(test_value_accessors)
add_qbuem_gtest(test_mutations)
add_qbuem_gtest(repro_bugs)
add_qbuem_gtest(test_stl_exhaustive)
add_qbuem_gtest(test_complex_stl)
# Download benchmark data
set(BENCHMARK_DATA_DIR ${CMAKE_CURRENT_BINARY_DIR})
if(NOT EXISTS ${BENCHMARK_DATA_DIR}/twitter.json)
    message(STATUS "Downloading twitter.json...")
    file(DOWNLOAD 
        https://raw.githubusercontent.com/simdjson/simdjson/master/jsonexamples/twitter.json
        ${BENCHMARK_DATA_DIR}/twitter.json
        SHOW_PROGRESS
    )
endif()

# Benchmark Executable

# Benchmark Executable

