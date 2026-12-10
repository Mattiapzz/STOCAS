add_executable(eval_core_example main.cc)
target_link_libraries(eval_core_example PRIVATE stocas::eval_core stocas::calculus_core
                                                stocas::atom_core stocas::symbol_table
                                                stocas::project_options)
