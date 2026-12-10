#pragma once

#include <cstddef>

/// @file
/// @brief M9-T3: minimal exported surface for extension module "a" of the
/// cross-extension symbol-identity regression test. See
/// test_cross_extension.py for what this proves; unlike
/// test/symbol_table/shared_singleton/ (which verifies the mechanism with
/// a throwaway, test-only symbol_table build), this links the real
/// production stocas::symbol_table target.
extern "C" {

/// @brief Registers (or looks up) @p name in @p namespace_name via the
/// real symbol_table singleton.
/// @return The registered symbol's process-wide id.
std::size_t ext_a_register(const char* namespace_name, const char* name);
}
