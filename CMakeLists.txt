cmake_minimum_required(VERSION 3.21)

project(
  stocas
  VERSION 0.1.0
  DESCRIPTION "StoCAS - Standalone Template-Oriented Computer Algebra System"
  LANGUAGES CXX)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

# Every installed shared library (symbol_table always, per M2-T5's forced
# SHARED exception; others too when BUILD_SHARED_LIBS=ON) must be able to
# find its sibling stocas shared libraries at runtime without an external
# LD_LIBRARY_PATH/DYLD_LIBRARY_PATH - by default CMake strips a library's
# build-tree RPATH down to empty at install time unless CMAKE_INSTALL_RPATH
# says otherwise, so an installed libatom_core.so (say) had no way to find
# libsymbol_table.so sitting right next to it. $ORIGIN (Linux)/@loader_path
# (macOS) makes every .so look in its own install directory, where every
# other stocas .so also lands (every module's install(TARGETS ...) uses the
# same CMAKE_INSTALL_LIBDIR). Must be set before add_subdirectory(src) so
# it's in scope when each module's targets are created. Found by M10-T3's
# out-of-tree consumer CI job (ubuntu-latest, shared install): without
# this, the consumer's executable loaded fine but failed at startup with
# "libsymbol_table.so: cannot open shared object file" - exactly the kind
# of "install()/export targets don't actually work downstream" gap that
# job exists to catch.
set(CMAKE_INSTALL_RPATH "$ORIGIN;@loader_path")
set(CMAKE_INSTALL_RPATH_USE_LINK_PATH TRUE)

include(ProjectOptions.cmake)
include(Dependencies.cmake)

if(STOCAS_BUILD_TESTS)
  enable_testing()
  include(cmake/CatchHelpers.cmake)
endif()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/CMakeLists.txt")
  add_subdirectory(src)
endif()

if(STOCAS_BUILD_TESTS AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/test/CMakeLists.txt")
  add_subdirectory(test)
endif()

if(STOCAS_BUILD_EXAMPLES AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/examples/CMakeLists.txt")
  add_subdirectory(examples)
endif()

# M10-T3: makes `find_package(stocas)` work for an out-of-tree consumer
# (examples/out_of_tree_consumer/) - every module's own CMakeLists.txt
# already does `install(TARGETS ... EXPORT <module>Targets)` per CLAUDE.md
# §6; this is the aggregating Config/ConfigVersion package a downstream
# find_package() call actually looks for, plus the custom Find modules
# (GMP/MPFR have no CMake-native package) a consumer needs on its own
# CMAKE_MODULE_PATH to resolve stocasConfig.cmake.in's find_dependency()
# calls.
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

set(STOCAS_INSTALLED_MODULES
    hello_core
    numerica_core
    algebra_core
    symbol_table
    atom_core
    poly_core
    pattern_core
    calculus_core
    tensor_core
    stream_core
    eval_core)

configure_package_config_file(
  cmake/stocasConfig.cmake.in "${CMAKE_CURRENT_BINARY_DIR}/stocasConfig.cmake"
  INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/stocas")
write_basic_package_version_file(
  "${CMAKE_CURRENT_BINARY_DIR}/stocasConfigVersion.cmake"
  VERSION ${PROJECT_VERSION}
  COMPATIBILITY SameMajorVersion)

install(FILES "${CMAKE_CURRENT_BINARY_DIR}/stocasConfig.cmake"
              "${CMAKE_CURRENT_BINARY_DIR}/stocasConfigVersion.cmake"
              "${CMAKE_CURRENT_SOURCE_DIR}/cmake/FindGMP.cmake"
              "${CMAKE_CURRENT_SOURCE_DIR}/cmake/FindMPFR.cmake"
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/stocas")
