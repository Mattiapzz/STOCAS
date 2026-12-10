add_executable(calculus_core_example main.cc)
target_link_libraries(calculus_core_example PRIVATE stocas::calculus_core stocas::atom_core
                                                    stocas::symbol_table stocas::project_options)
