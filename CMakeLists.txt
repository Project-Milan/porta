cmake_minimum_required(VERSION 3.20)
project(porta VERSION 0.1.0 LANGUAGES CXX)

# Tests build only when porta is the top-level project, not when it is pulled into another build.
option(PORTA_BUILD_TESTS "Build porta's tests" ${PROJECT_IS_TOP_LEVEL})

add_library(porta STATIC
    src/file_io.cpp
    src/flag.cpp
    src/log.cpp)
add_library(porta::porta ALIAS porta)
target_compile_features(porta PUBLIC cxx_std_20)
target_include_directories(porta PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
                                        $<INSTALL_INTERFACE:include>)

if(MSVC)
    target_compile_options(porta PRIVATE /W4)
else()
    target_compile_options(porta PRIVATE -Wall -Wextra)
endif()

if(PORTA_BUILD_TESTS)
    enable_testing()
    set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

    add_executable(log_tests tests/log_tests.cpp tests/log_strip.cpp)
    target_link_libraries(log_tests PRIVATE porta::porta)
    add_test(NAME log_tests COMMAND log_tests)

    add_executable(flag_tests tests/flag_tests.cpp)
    target_link_libraries(flag_tests PRIVATE porta::porta)
    add_test(NAME flag_tests COMMAND flag_tests)
    set_tests_properties(flag_tests PROPERTIES ENVIRONMENT
        "FLAG_TEST_INT=-42;FLAG_TEST_FLOAT=2.5;FLAG_TEST_BOOL=Yes;FLAG_TEST_EMPTY=;FLAG_TEST_GARBAGE=12abc")

    add_executable(binary_stream_tests tests/binary_stream_tests.cpp)
    target_link_libraries(binary_stream_tests PRIVATE porta::porta)
    add_test(NAME binary_stream_tests COMMAND binary_stream_tests)

    add_executable(vec_tests tests/vec_tests.cpp)
    target_link_libraries(vec_tests PRIVATE porta::porta)
    add_test(NAME vec_tests COMMAND vec_tests)
endif()

include(GNUInstallDirs)
install(TARGETS porta EXPORT portaTargets ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(DIRECTORY include/porta DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(EXPORT portaTargets NAMESPACE porta:: DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/porta FILE portaConfig.cmake)
