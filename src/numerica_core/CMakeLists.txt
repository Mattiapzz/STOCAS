# src/numerica_core/CMakeLists.txt

file(GLOB numerica_core_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cc")
add_library(numerica_core ${numerica_core_sources})
add_library(stocas::numerica_core ALIAS numerica_core)

target_include_directories(
  numerica_core
  PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
         $<INSTALL_INTERFACE:include>)

target_compile_features(numerica_core PUBLIC cxx_std_20)
# GMP is an implementation detail (big_int.hh never exposes GMP types), so
# it's linked PRIVATE and wrapped in $<BUILD_INTERFACE:> alongside the other
# non-exported dependencies to keep it out of numerica_coreTargets.cmake.
#
# project_options_strict (-Werror/-WX when STOCAS_ENABLE_WARNINGS_AS_ERRORS
# is on): numerica_core is M1, the project's oldest and most foundational
# module - "mature enough" per CLAUDE.md §10's module-by-module rollout.
target_link_libraries(
  numerica_core
  PRIVATE $<BUILD_INTERFACE:GMP::GMP> $<BUILD_INTERFACE:MPFR::MPFR>
          $<BUILD_INTERFACE:stocas::project_options_strict> $<BUILD_INTERFACE:stocas::sanitizers>)

include(GNUInstallDirs)
install(TARGETS numerica_core EXPORT numerica_coreTargets)
install(DIRECTORY include/numerica_core DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(
  EXPORT numerica_coreTargets
  FILE numerica_coreTargets.cmake
  NAMESPACE stocas::
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/numerica_core)
