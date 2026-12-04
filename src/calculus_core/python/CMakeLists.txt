# src/calculus_core/python/CMakeLists.txt
#
# C API + ctypes wrapper for calculus_core, per CLAUDE.md §9. The C API is
# always built as a shared library regardless of BUILD_SHARED_LIBS, since
# ctypes.CDLL() requires a dynamic library to load at runtime.
# calculus_core's own atom_core/symbol_table dependencies are already
# PUBLIC on stocas::calculus_core, so linking that alone is enough; the
# include path to atom_core's python/ dir is added separately below so
# this module can reuse AtomCoreAtom/AtomCoreAtomStore's header-only type
# definitions (see calculus_core_c_api.hh's file comment) without linking
# atom_core_c_api's shared library.

add_library(calculus_core_c_api SHARED calculus_core_c_api.cc)
add_library(stocas::calculus_core_c_api ALIAS calculus_core_c_api)

target_include_directories(calculus_core_c_api
                           PRIVATE ${CMAKE_SOURCE_DIR}/src/atom_core/python)
target_link_libraries(calculus_core_c_api PRIVATE stocas::calculus_core stocas::project_options
                                                  stocas::sanitizers)
target_compile_definitions(calculus_core_c_api PRIVATE CALCULUS_CORE_BUILDING_SHARED)
set_target_properties(calculus_core_c_api PROPERTIES CXX_VISIBILITY_PRESET hidden)

include(GNUInstallDirs)
install(TARGETS calculus_core_c_api DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(FILES calculus_core.py DESTINATION ${CMAKE_INSTALL_LIBDIR}/calculus_core)

# Copy the wrapper + compiled C API next to each other in the build tree so
# calculus_core.py's _load_library() finds the library without installing.
add_custom_command(
  TARGET calculus_core_c_api
  POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/calculus_core.py
          $<TARGET_FILE_DIR:calculus_core_c_api>/calculus_core.py)

if(STOCAS_BUILD_TESTS)
  # calculus_core.py imports atom_core.py (its Atom objects are the
  # argument/return type for derivative()/taylor_series()), so both
  # directories must be on PYTHONPATH - joined with the platform's native
  # path-list separator (':' POSIX, ';' Windows).
  if(WIN32)
    set(_calculus_core_pythonpath_sep ";")
  else()
    set(_calculus_core_pythonpath_sep ":")
  endif()
  add_test(
    NAME calculus_core_python_tests
    COMMAND
      ${CMAKE_COMMAND} -E env
      "PYTHONPATH=$<TARGET_FILE_DIR:calculus_core_c_api>${_calculus_core_pythonpath_sep}$<TARGET_FILE_DIR:atom_core_c_api>"
      python3 -m pytest ${CMAKE_CURRENT_SOURCE_DIR}/tests -q)
  set_tests_properties(calculus_core_python_tests PROPERTIES LABELS "calculus_core;python")
endif()
