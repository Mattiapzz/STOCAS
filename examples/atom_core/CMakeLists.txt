add_executable(atom_core_example main.cc)
target_link_libraries(atom_core_example PRIVATE stocas::atom_core stocas::symbol_table
                                                stocas::project_options)
