add_executable(pattern_core_example main.cc)
target_link_libraries(pattern_core_example PRIVATE stocas::pattern_core stocas::atom_core
                                                   stocas::project_options)
