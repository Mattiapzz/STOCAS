# test/python_cross_extension/CMakeLists.txt
#
# M9-T3: cross-extension-module symbol-identity test. Does not mirror any
# single src/<module> (see roadmap.md's M9-T3 entry) - it spans multiple
# independently-built shared libraries on purpose, to prove symbol_table's
# singleton is actually shared across shared-library boundaries (M2-T5's
# decision), mirroring the original symbolica.core +
# symbolica.community.example split.
#
# Two complementary checks:
#  - ext_a/ext_b: a minimal, purpose-built pair of shared libraries that
#    each link the real stocas::symbol_table target directly and expose raw
#    Symbol::id()/symbol_name() - the most surgical possible proof that a
#    symbol registered via one is literally the same Symbol via the other.
#  - test_cross_extension_symbol_identity.py: the real-world regression,
#    exercising the exact bug found during M9-T2 (atom_core_c_api's parser
#    vs. calculus_core_c_api's derivative-hook registry, see that file's
#    docstring).

if(NOT STOCAS_BUILD_TESTS)
  return()
endif()

# No CXX_VISIBILITY_PRESET hidden here (unlike the production *_c_api
# targets, CLAUDE.md §9): these are minimal test-only scaffolding loaded
# directly by ctypes via dlsym, with no export macro of their own - default
# visibility is what makes ext_a_register()/ext_b_register() findable.
add_library(cross_ext_a SHARED ext_a_c_api.cc)
target_link_libraries(cross_ext_a PRIVATE stocas::symbol_table stocas::project_options
                                          stocas::sanitizers)

add_library(cross_ext_b SHARED ext_b_c_api.cc)
target_link_libraries(cross_ext_b PRIVATE stocas::symbol_table stocas::project_options
                                          stocas::sanitizers)

if(WIN32)
  set(_cross_extension_pythonpath_sep ";")
else()
  set(_cross_extension_pythonpath_sep ":")
endif()

add_test(
  NAME python_cross_extension_symbol_id_tests
  COMMAND
    ${CMAKE_COMMAND} -E env
    "CROSS_EXT_A_PATH=$<TARGET_FILE:cross_ext_a>"
    "CROSS_EXT_B_PATH=$<TARGET_FILE:cross_ext_b>"
    python3 -m pytest ${CMAKE_CURRENT_SOURCE_DIR}/test_cross_extension.py -q)
set_tests_properties(python_cross_extension_symbol_id_tests
                      PROPERTIES LABELS "python_cross_extension;python")

add_test(
  NAME python_cross_extension_symbol_identity_tests
  COMMAND
    ${CMAKE_COMMAND} -E env
    "PYTHONPATH=$<TARGET_FILE_DIR:atom_core_c_api>${_cross_extension_pythonpath_sep}$<TARGET_FILE_DIR:calculus_core_c_api>"
    python3 -m pytest
    ${CMAKE_CURRENT_SOURCE_DIR}/test_cross_extension_symbol_identity.py -q)
set_tests_properties(python_cross_extension_symbol_identity_tests
                      PROPERTIES LABELS "python_cross_extension;python")
