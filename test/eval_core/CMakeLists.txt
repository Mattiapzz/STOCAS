file(GLOB eval_core_test_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cc")

stocas_add_catch_test(
  NAME eval_core_tests
  SOURCES ${eval_core_test_sources}
  LINK_LIBRARIES stocas::eval_core stocas::atom_core stocas::symbol_table stocas::calculus_core
                 stocas::poly_core stocas::algebra_core
  LABELS eval_core)
