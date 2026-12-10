# src/stream_core/CMakeLists.txt

file(GLOB stream_core_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cc")
add_library(stream_core ${stream_core_sources})
add_library(stocas::stream_core ALIAS stream_core)

target_include_directories(
  stream_core
  PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
         $<INSTALL_INTERFACE:include>)

target_compile_features(stream_core PUBLIC cxx_std_20)

# parallel_stream.cc (M7-T2) uses std::thread directly, which needs
# explicit Threads::Threads linkage on some platforms (notably
# Linux/glibc) - same rationale as pattern_core/CMakeLists.txt's identical
# find_package.
find_package(Threads REQUIRED)

# atom_core (Atom/AtomView/AtomStore) and symbol_table (Symbol, get_symbol,
# symbol_name) both appear in term_streamer.hh's public API, so both are
# PUBLIC. numerica_core (BigInt/Rational) is only used in the .cc (Num
# encoding), so PRIVATE.
#
# project_options_strict: M7, mature per CLAUDE.md §10's module-by-module
# rollout (see numerica_core/CMakeLists.txt's identical note).
target_link_libraries(
  stream_core
  PUBLIC stocas::atom_core stocas::symbol_table
  PRIVATE stocas::numerica_core Threads::Threads
          $<BUILD_INTERFACE:stocas::project_options_strict> $<BUILD_INTERFACE:stocas::sanitizers>)

include(GNUInstallDirs)
install(TARGETS stream_core EXPORT stream_coreTargets)
install(DIRECTORY include/stream_core DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(
  EXPORT stream_coreTargets
  FILE stream_coreTargets.cmake
  NAMESPACE stocas::
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/stream_core)
