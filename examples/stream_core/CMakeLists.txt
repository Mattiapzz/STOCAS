add_executable(stream_core_example main.cc)
target_link_libraries(stream_core_example PRIVATE stocas::stream_core stocas::atom_core
                                                  stocas::symbol_table stocas::project_options)
