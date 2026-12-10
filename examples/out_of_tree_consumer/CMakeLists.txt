# examples/out_of_tree_consumer/CMakeLists.txt
#
# M10-T3: a genuinely standalone CMake project - its own project(), never
# add_subdirectory()'d from the main stocas build (see
# examples/CMakeLists.txt's comment). Only ever configured against an
# INSTALLED copy of stocas (`-DCMAKE_PREFIX_PATH=<install prefix>`), to
# prove find_package(stocas) + the exported stocas::<module> targets are
# actually consumable downstream - the real test of CLAUDE.md §6's
# install()/export contract, not just that the in-tree build works.

cmake_minimum_required(VERSION 3.21)
project(stocas_out_of_tree_consumer LANGUAGES CXX)

find_package(stocas REQUIRED)

add_executable(out_of_tree_consumer main.cc)
target_link_libraries(out_of_tree_consumer PRIVATE stocas::numerica_core stocas::algebra_core
                                                   stocas::symbol_table stocas::atom_core
                                                   stocas::tensor_core)
target_compile_features(out_of_tree_consumer PRIVATE cxx_std_20)
