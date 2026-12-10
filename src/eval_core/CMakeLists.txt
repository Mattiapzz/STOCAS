# src/eval_core/CMakeLists.txt

file(GLOB eval_core_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cc")
add_library(eval_core ${eval_core_sources})
add_library(stocas::eval_core ALIAS eval_core)

target_include_directories(
  eval_core
  PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
         $<INSTALL_INTERFACE:include>)

target_compile_features(eval_core PUBLIC cxx_std_20)

# atom_core (Atom/AtomView) and symbol_table (Symbol) both appear in
# interpreter.hh's public API, so both are PUBLIC. poly_core is PUBLIC too
# (polynomial_compile.hh's compile() overload takes a
# MultivariatePolynomial<RationalField> directly) - the M8-T1-deferred
# follow-up task (see interpreter.hh's file comment) that adds it.
#
# project_options_strict: M8, mature per CLAUDE.md §10's module-by-module
# rollout (see numerica_core/CMakeLists.txt's identical note).
target_link_libraries(
  eval_core
  PUBLIC stocas::atom_core stocas::symbol_table stocas::poly_core
  PRIVATE ${CMAKE_DL_LIBS} $<BUILD_INTERFACE:stocas::project_options_strict>
          $<BUILD_INTERFACE:stocas::sanitizers>)

# codegen.cc (M8-T3) shells out to the same C++ compiler this build itself
# uses, to compile its own generated source at runtime - CMAKE_DL_LIBS
# above is dlopen/dlsym's link requirement (empty on platforms, e.g.
# macOS, where it's part of libc already; CMake supplies -ldl where it
# isn't, e.g. glibc).
target_compile_definitions(eval_core PRIVATE STOCAS_CXX_COMPILER="${CMAKE_CXX_COMPILER}")

include(GNUInstallDirs)
install(TARGETS eval_core EXPORT eval_coreTargets)
install(DIRECTORY include/eval_core DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(
  EXPORT eval_coreTargets
  FILE eval_coreTargets.cmake
  NAMESPACE stocas::
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/eval_core)
