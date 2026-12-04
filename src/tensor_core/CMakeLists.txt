# src/tensor_core/CMakeLists.txt
#
# tensor_core::Matrix<R> is fully generic (every member is a function
# template over the ring type R, like poly_core::MultivariatePolynomial) -
# unlike poly_core (which has monomial.cc as a non-template compiled TU
# giving it a non-empty library target) there is no non-generic glue code
# here, so this is declared as a CMake INTERFACE library rather than adding
# a dummy .cc purely to get a non-empty STATIC/SHARED target.

add_library(tensor_core INTERFACE)
add_library(stocas::tensor_core ALIAS tensor_core)

target_include_directories(
  tensor_core INTERFACE $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
                        $<INSTALL_INTERFACE:include>)

target_compile_features(tensor_core INTERFACE cxx_std_20)

# algebra_core (Ring/Field concepts, row_reduce) is the only dependency -
# matrix.hh works over any Ring-satisfying type, it never needs poly_core/
# atom_core/symbol_table itself (callers who plug a RationalPolynomialField
# element type in bring those in on their own).
target_link_libraries(tensor_core INTERFACE stocas::algebra_core)

include(GNUInstallDirs)
install(TARGETS tensor_core EXPORT tensor_coreTargets)
install(DIRECTORY include/tensor_core DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(
  EXPORT tensor_coreTargets
  FILE tensor_coreTargets.cmake
  NAMESPACE stocas::
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/tensor_core)

add_subdirectory(python)
