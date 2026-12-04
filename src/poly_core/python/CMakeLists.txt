# src/poly_core/python/CMakeLists.txt
#
# C API + ctypes wrapper for poly_core, per CLAUDE.md §9 (see
# calculus_core/python/CMakeLists.txt's identical comment on reusing
# atom_core's AtomCoreAtom header without linking atom_core_c_api's
# shared library).

add_library(poly_core_c_api SHARED poly_core_c_api.cc)
add_library(stocas::poly_core_c_api ALIAS poly_core_c_api)

target_include_directories(poly_core_c_api PRIVATE ${CMAKE_SOURCE_DIR}/src/atom_core/python)
target_link_libraries(poly_core_c_api PRIVATE stocas::poly_core stocas::algebra_core
                                              stocas::project_options stocas::sanitizers)
target_compile_definitions(poly_core_c_api PRIVATE POLY_CORE_BUILDING_SHARED)
set_target_properties(poly_core_c_api PROPERTIES CXX_VISIBILITY_PRESET hidden)

include(GNUInstallDirs)
install(TARGETS poly_core_c_api DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(FILES poly_core.py DESTINATION ${CMAKE_INSTALL_LIBDIR}/poly_core)

add_custom_command(
  TARGET poly_core_c_api
  POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/poly_core.py
          $<TARGET_FILE_DIR:poly_core_c_api>/poly_core.py)

if(STOCAS_BUILD_TESTS)
  # poly_core.py imports atom_core.py - both directories must be on
  # PYTHONPATH (see calculus_core/python/CMakeLists.txt's identical note).
  if(WIN32)
    set(_poly_core_pythonpath_sep ";")
  else()
    set(_poly_core_pythonpath_sep ":")
  endif()
  add_test(
    NAME poly_core_python_tests
    COMMAND
      ${CMAKE_COMMAND} -E env
      "PYTHONPATH=$<TARGET_FILE_DIR:poly_core_c_api>${_poly_core_pythonpath_sep}$<TARGET_FILE_DIR:atom_core_c_api>"
      python3 -m pytest ${CMAKE_CURRENT_SOURCE_DIR}/tests -q)
  set_tests_properties(poly_core_python_tests PROPERTIES LABELS "poly_core;python")
endif()
