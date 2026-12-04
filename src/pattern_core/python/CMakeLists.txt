# src/pattern_core/python/CMakeLists.txt
#
# C API + ctypes wrapper for pattern_core, per CLAUDE.md §9 (see
# calculus_core/python/CMakeLists.txt's identical comment on reusing
# atom_core's AtomCoreAtom header without linking atom_core_c_api's
# shared library).

add_library(pattern_core_c_api SHARED pattern_core_c_api.cc)
add_library(stocas::pattern_core_c_api ALIAS pattern_core_c_api)

target_include_directories(pattern_core_c_api PRIVATE ${CMAKE_SOURCE_DIR}/src/atom_core/python)
target_link_libraries(pattern_core_c_api PRIVATE stocas::pattern_core stocas::project_options
                                                 stocas::sanitizers)
target_compile_definitions(pattern_core_c_api PRIVATE PATTERN_CORE_BUILDING_SHARED)
set_target_properties(pattern_core_c_api PROPERTIES CXX_VISIBILITY_PRESET hidden)

include(GNUInstallDirs)
install(TARGETS pattern_core_c_api DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(FILES pattern_core.py DESTINATION ${CMAKE_INSTALL_LIBDIR}/pattern_core)

add_custom_command(
  TARGET pattern_core_c_api
  POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/pattern_core.py
          $<TARGET_FILE_DIR:pattern_core_c_api>/pattern_core.py)

if(STOCAS_BUILD_TESTS)
  # pattern_core.py imports atom_core.py - both directories must be on
  # PYTHONPATH (see calculus_core/python/CMakeLists.txt's identical note).
  if(WIN32)
    set(_pattern_core_pythonpath_sep ";")
  else()
    set(_pattern_core_pythonpath_sep ":")
  endif()
  add_test(
    NAME pattern_core_python_tests
    COMMAND
      ${CMAKE_COMMAND} -E env
      "PYTHONPATH=$<TARGET_FILE_DIR:pattern_core_c_api>${_pattern_core_pythonpath_sep}$<TARGET_FILE_DIR:atom_core_c_api>"
      python3 -m pytest ${CMAKE_CURRENT_SOURCE_DIR}/tests -q)
  set_tests_properties(pattern_core_python_tests PROPERTIES LABELS "pattern_core;python")
endif()
