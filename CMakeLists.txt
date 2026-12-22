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

# Unlike ELF/Mach-O, a Windows DLL exports *nothing* by default - every
# symbol needs an explicit __declspec(dllexport), which none of the "pure"
# core libraries (numerica_core, atom_core, algebra_core, ...) have, since
# they were never designed with a hand-written export surface in mind
# (only the python/*_c_api libraries were, via their own *_export.hh
# macros + CXX_VISIBILITY_PRESET hidden). Without this, link.exe produces
# a DLL with zero exported symbols and - critically - *no .lib import
# library at all*, so every downstream target fails with LNK1104 "cannot
# open file '...core.lib'": not a build-order race, a deterministic
# consequence of building these libraries SHARED on Windows at all.
# CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS auto-exports every symbol from a
# target's object files unless that target already uses explicit
# dllexport (as the python/*_c_api libraries do), so it only affects the
# libraries that actually need it. Found by the BUILD_SHARED_LIBS=ON
# (windows-latest) CI leg's first-ever real (workflow_dispatch) run
# (M10-T4's calendar-diversity check surfaced this - every prior "green"
# result for this leg on push/PR was a no-op skip, see the `on:` block's
# comment in ci.yml). Must be set before add_subdirectory(src), same as
# CMAKE_INSTALL_RPATH above.
set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)

# Unlike Linux/macOS (CMAKE_INSTALL_RPATH above, which also covers the
# build tree via rpath-link/BUILD_RPATH), Windows has no RPATH equivalent
# for *build-tree* executables - a .exe finds a dependent DLL only if it's
# on PATH or sitting in the .exe's own directory. symbol_table is always
# SHARED regardless of BUILD_SHARED_LIBS (M2-T5's forced exception), so
# every test/example executable on every Windows configuration
# transitively depends on a DLL built in a *different* output directory
# (src/symbol_table/<config>/ vs. test/<module>/<config>/) - ctest then
# fails every test with STATUS_DLL_NOT_FOUND (0xc0000135) before the test
# body itself ever runs. Routing every target's runtime output (.exe and
# .dll alike) through one shared per-config directory means every
# dependent DLL is always right next to the .exe that needs it, matching
# what CMAKE_INSTALL_RPATH already guarantees for the *installed* tree.
# Found by windows-msvc's and BUILD_SHARED_LIBS=ON (windows-latest)'s
# first-ever real CI runs, same M10-T4 calendar-diversity check as above.
if(WIN32)
  set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endif()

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
