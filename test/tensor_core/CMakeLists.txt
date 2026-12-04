file(GLOB tensor_core_test_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cc")

# tensor_core::Matrix<R> is tested over three ring instantiations (M6-T3)
# including poly_core::RationalPolynomialField (the parametric-entry case,
# M6-T4's flagship integration test) - poly_core/atom_core/symbol_table are
# linked here even though tensor_core itself only depends on algebra_core.
stocas_add_catch_test(
  NAME tensor_core_tests
  SOURCES ${tensor_core_test_sources}
  LINK_LIBRARIES stocas::tensor_core stocas::algebra_core stocas::numerica_core stocas::poly_core
                 stocas::symbol_table stocas::atom_core
  LABELS tensor_core)
