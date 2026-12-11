# CatchHelpers.cmake
#
# Reusable helper so per-module test/<module>/CMakeLists.txt files don't
# each repeat the Catch2 target/discovery boilerplate (CLAUDE.md §8: one
# test binary per module, registered via catch_discover_tests).
#
# Usage:
#   stocas_add_catch_test(
#     NAME <module>_tests
#     SOURCES test_widget.cc test_gadget.cc
#     LINK_LIBRARIES stocas::<module>
#     LABELS <module>
#   )

include("${catch2_SOURCE_DIR}/extras/Catch.cmake")

function(stocas_add_catch_test)
  set(options)
  set(one_value_args NAME)
  set(multi_value_args SOURCES LINK_LIBRARIES LABELS)
  cmake_parse_arguments(ARG "${options}" "${one_value_args}" "${multi_value_args}" ${ARGN})

  add_executable(${ARG_NAME} ${ARG_SOURCES})
  target_link_libraries(${ARG_NAME} PRIVATE Catch2::Catch2WithMain ${ARG_LINK_LIBRARIES}
                                             stocas::project_options stocas::sanitizers)

  # DISCOVERY_MODE PRE_TEST (rather than the default POST_BUILD): POST_BUILD
  # runs the freshly linked test executable immediately, at build time, to
  # enumerate its Catch2 test cases - but on Windows with a vcpkg toolchain,
  # vcpkg's own DLL-copy step (`z-applocal`, which puts GMP/MPFR's DLLs next
  # to the executable) is a separate POST_BUILD step with no guaranteed
  # ordering against CMake's own discovery step. If discovery runs first,
  # the executable can't find its DLLs yet and exits with STATUS_DLL_NOT_FOUND
  # (0xc0000135), failing the whole build (found by BUILD_SHARED_LIBS=ON
  # (windows-latest)'s first-ever real CI run). PRE_TEST defers discovery to
  # `ctest` invocation time instead, by which point the build (including
  # vcpkg's DLL copy) has already finished - this is Catch2's own documented
  # fix for exactly this build-vs-runtime-dependency ordering problem.
  catch_discover_tests(
    ${ARG_NAME}
    TEST_PREFIX "${ARG_NAME}::"
    PROPERTIES LABELS "${ARG_LABELS}"
    DISCOVERY_MODE PRE_TEST)
endfunction()
