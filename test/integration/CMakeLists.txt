# test/integration/CMakeLists.txt
#
# M10-T1: end-to-end integration tests replicating the three worked
# examples from the original design discussion (roadmap.md §"Milestone
# 10"): parametric linear system solve, series expansion of the pendulum
# torque example, and a derivative + simplify pipeline. `module: null` in
# tasks.yaml (cross-cutting, not owned by any single src/<module>) - this
# directory doesn't mirror a single src/ module, it spans most of them.

file(GLOB integration_test_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cc")

stocas_add_catch_test(
  NAME integration_tests
  SOURCES ${integration_test_sources}
  LINK_LIBRARIES stocas::tensor_core stocas::algebra_core stocas::numerica_core stocas::poly_core
                 stocas::symbol_table stocas::atom_core stocas::calculus_core stocas::eval_core
  LABELS integration)
