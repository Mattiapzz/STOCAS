file(GLOB stream_core_test_sources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cc")
list(REMOVE_ITEM stream_core_test_sources "${CMAKE_CURRENT_SOURCE_DIR}/fuzz_term_streamer.cc")

stocas_add_catch_test(
  NAME stream_core_tests
  SOURCES ${stream_core_test_sources}
  LINK_LIBRARIES stocas::stream_core stocas::atom_core stocas::numerica_core stocas::symbol_table
  LABELS stream_core)

# M7 fuzz target: opt-in (STOCAS_ENABLE_FUZZING), requires clang's libFuzzer
# - not part of the default build or the regular Catch2 binary above
# (fuzz_term_streamer.cc is excluded from it), same shape as
# atom_core/fuzz_parser.cc (M3-T2) and pattern_core/fuzz_matcher.cc (M5-GATE).
if(STOCAS_ENABLE_FUZZING)
  add_executable(stream_core_fuzz_term_streamer fuzz_term_streamer.cc)
  target_link_libraries(stream_core_fuzz_term_streamer PRIVATE stocas::stream_core stocas::atom_core
                                                                stocas::numerica_core
                                                                stocas::symbol_table)
  target_compile_options(stream_core_fuzz_term_streamer PRIVATE -fsanitize=fuzzer,address)
  target_link_options(stream_core_fuzz_term_streamer PRIVATE -fsanitize=fuzzer,address)
endif()
