cmake_minimum_required(VERSION 3.15)
project(PaNTA VERSION 0.1.0 LANGUAGES CXX)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

add_library(PaNTA STATIC src/path_newton.cpp src/tntp.cpp)
add_library(PaNTA::PaNTA ALIAS PaNTA)
target_compile_features(PaNTA PUBLIC cxx_std_17)
target_include_directories(PaNTA PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
set_target_properties(PaNTA PROPERTIES POSITION_INDEPENDENT_CODE ON)

option(PANTA_BUILD_TESTS "Build PaNTA assignment tests" OFF)
if(PANTA_BUILD_TESTS)
    enable_testing()
    add_executable(panta_tests tests/test.cpp)
    target_link_libraries(panta_tests PRIVATE PaNTA::PaNTA)
    add_test(NAME assignment COMMAND panta_tests)
endif()

set(panta_config_dir "${CMAKE_INSTALL_LIBDIR}/cmake/PaNTA")
install(TARGETS PaNTA EXPORT PaNTATargets ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}")
install(FILES include/path_newton.hpp DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
install(EXPORT PaNTATargets FILE PaNTAConfig.cmake NAMESPACE PaNTA::
    DESTINATION "${panta_config_dir}")
write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/PaNTAConfigVersion.cmake"
    VERSION "${PROJECT_VERSION}" COMPATIBILITY SameMinorVersion)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/PaNTAConfigVersion.cmake"
    DESTINATION "${panta_config_dir}")
