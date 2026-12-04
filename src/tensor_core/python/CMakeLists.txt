# src/tensor_core/python/CMakeLists.txt
#
# C API + ctypes wrapper for tensor_core, per CLAUDE.md §9. Unlike the
# other M9-T2 modules, tensor_core_c_api does not depend on atom_core at
# all (Matrix<R> is purely numeric) - so there is no extra atom_core/python
# include directory and no dual-PYTHONPATH test wiring to set up.

add_library(tensor_core_c_api SHARED tensor_core_c_api.cc)
add_library(stocas::tensor_core_c_api ALIAS tensor_core_c_api)

target_link_libraries(tensor_core_c_api PRIVATE stocas::tensor_core stocas::algebra_core
                                                stocas::project_options stocas::sanitizers)
target_compile_definitions(tensor_core_c_api PRIVATE TENSOR_CORE_BUILDING_SHARED)
set_target_properties(tensor_core_c_api PROPERTIES CXX_VISIBILITY_PRESET hidden)

include(GNUInstallDirs)
install(TARGETS tensor_core_c_api DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(FILES tensor_core.py DESTINATION ${CMAKE_INSTALL_LIBDIR}/tensor_core)

add_custom_command(
  TARGET tensor_core_c_api
  POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/tensor_core.py
          $<TARGET_FILE_DIR:tensor_core_c_api>/tensor_core.py)

if(STOCAS_BUILD_TESTS)
  add_test(
    NAME tensor_core_python_tests
    COMMAND ${CMAKE_COMMAND} -E env "PYTHONPATH=$<TARGET_FILE_DIR:tensor_core_c_api>" python3 -m
            pytest ${CMAKE_CURRENT_SOURCE_DIR}/tests -q)
  set_tests_properties(tensor_core_python_tests PROPERTIES LABELS "tensor_core;python")
endif()
