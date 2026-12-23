# bindings/c/CMakeLists.txt — qbuem-json C Shared Library

add_library(qbuem_json_c SHARED qbuem_json_c.cpp)
target_link_libraries(qbuem_json_c PRIVATE qbuem_json::qbuem_json)
target_compile_features(qbuem_json_c PRIVATE cxx_std_20)
target_include_directories(qbuem_json_c
    PUBLIC  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    PRIVATE $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/include>)

set_target_properties(qbuem_json_c PROPERTIES
    VERSION   2.0.0
    SOVERSION 2
    PUBLIC_HEADER qbuem_json_c.h
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON)

# Install targets
install(TARGETS qbuem_json_c
    LIBRARY       DESTINATION lib
    PUBLIC_HEADER DESTINATION include)

if(QBUEM_JSON_BUILD_TESTS)
    enable_language(C)
    add_executable(qbuem_json_c_test test.c)
    target_link_libraries(qbuem_json_c_test PRIVATE qbuem_json_c)
    add_test(NAME CInterface COMMAND qbuem_json_c_test)
endif()
