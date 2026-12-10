add_executable(poly_core_example main.cc)
target_link_libraries(poly_core_example PRIVATE stocas::poly_core stocas::atom_core
                                                stocas::algebra_core stocas::symbol_table
                                                stocas::project_options)
