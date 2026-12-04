# src/atom_core/python/CMakeLists.txt
#
# C API + ctypes wrapper for atom_core, per CLAUDE.md §9. The C API is
# always built as a shared library regardless of BUILD_SHARED_LIBS, since
# ctypes.CDLL() requires a dynamic library to load at runtime. atom_core's
# own numerica_core/symbol_table dependencies are already PUBLIC on
# stocas::atom_core, so linking that alone is enough here.

add_library(atom_core_c_api SHARED atom_core_c_api.cc)
add_library(stocas::atom_core_c_api ALIAS atom_core_c_api)

target_link_libraries(atom_core_c_api PRIVATE stocas::atom_core stocas::project_options
                                               stocas::sanitizers)
target_compile_definitions(atom_core_c_api PRIVATE ATOM_CORE_BUILDING_SHARED)
set_target_properties(atom_core_c_api PROPERTIES CXX_VISIBILITY_PRESET hidden)

include(GNUInstallDirs)
install(TARGETS atom_core_c_api DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(FILES atom_core.py DESTINATION ${CMAKE_INSTALL_LIBDIR}/atom_core)

# Copy the wrapper + compiled C API next to each other in the build tree so
# atom_core.py's _load_library() finds the library without installing.
add_custom_command(
  TARGET atom_core_c_api
  POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/atom_core.py
          $<TARGET_FILE_DIR:atom_core_c_api>/atom_core.py)

if(STOCAS_BUILD_TESTS)
  add_test(
    NAME atom_core_python_tests
    COMMAND ${CMAKE_COMMAND} -E env PYTHONPATH=$<TARGET_FILE_DIR:atom_core_c_api> python3 -m pytest
            ${CMAKE_CURRENT_SOURCE_DIR}/tests -q)
  set_tests_properties(atom_core_python_tests PROPERTIES LABELS "atom_core;python")
endif()
