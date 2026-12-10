add_executable(tensor_core_example main.cc)
target_link_libraries(tensor_core_example PRIVATE stocas::tensor_core stocas::algebra_core
                                                  stocas::numerica_core stocas::project_options)
