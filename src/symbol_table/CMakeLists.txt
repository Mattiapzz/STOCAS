# src/symbol_table/CMakeLists.txt
#
# Deliberate, documented exception to CLAUDE.md §6's "let BUILD_SHARED_LIBS
# decide, never hardcode STATIC/SHARED": symbol_table is unconditionally
# SHARED, regardless of BUILD_SHARED_LIBS. Rationale (M2-T5's decision,
# roadmap.md's risk register "template/ODR issues across shared libs"
# row): symbol_table holds the process-wide symbol-table singleton: if it
# were static (the default), every *_c_api.so (CLAUDE.md §9 - each is
# always built SHARED regardless of BUILD_SHARED_LIBS, since ctypes needs
# a loadable library) that transitively depends on it would statically
# embed its own private, independent copy of that singleton. Two such
# .so's loaded into the same Python process (e.g. atom_core_c_api.so and
# calculus_core_c_api.so, both needed together once a second module's
# bindings exist) would then disagree on every Symbol's identity -
# confirmed in practice while building M9-T2's calculus_core bindings
# (a Fun call's head symbol, registered by atom_core_c_api.so, didn't
# match calculus_core_c_api.so's own copy of the same nominal symbol).
# Forcing this one module to always be a single shared library - that
# every other target (static or shared) dynamically links against instead
# of embedding - is exactly M2-T5's documented fix, previously verified
# only under the opt-in BUILD_SHARED_LIBS=ON leg (see
# test/symbol_table/shared_singleton/) rather than enforced for the
# project's actual default (static) build configuration.
file(GLOB symbol_table_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cc")
add_library(symbol_table SHARED ${symbol_table_sources})
add_library(stocas::symbol_table ALIAS symbol_table)

target_include_directories(
  symbol_table
  PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
         $<INSTALL_INTERFACE:include>)

target_compile_features(symbol_table PUBLIC cxx_std_20)

# project_options_strict: M2, mature per CLAUDE.md §10's module-by-module
# rollout (see numerica_core/CMakeLists.txt's identical note).
target_link_libraries(
  symbol_table
  PRIVATE $<BUILD_INTERFACE:stocas::project_options_strict> $<BUILD_INTERFACE:stocas::sanitizers>)

include(GNUInstallDirs)
install(TARGETS symbol_table EXPORT symbol_tableTargets)
install(DIRECTORY include/symbol_table DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(
  EXPORT symbol_tableTargets
  FILE symbol_tableTargets.cmake
  NAMESPACE stocas::
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/symbol_table)
