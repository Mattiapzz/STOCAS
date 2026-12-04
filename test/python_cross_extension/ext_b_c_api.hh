#pragma once

#include <cstddef>

/// @file
/// @brief M9-T3: minimal exported surface for extension module "b" of the
/// cross-extension symbol-identity regression test. See ext_a_c_api.hh's
/// file comment for the full rationale.
extern "C" {

/// @brief Registers (or looks up) @p name in @p namespace_name via the
/// real symbol_table singleton.
/// @return The registered symbol's process-wide id.
std::size_t ext_b_register(const char* namespace_name, const char* name);

/// @brief Looks up @p name in @p namespace_name and writes its fully
/// qualified `"namespace::name"` string into @p buffer.
/// @param buffer Destination buffer.
/// @param buffer_size Size of @p buffer in bytes.
/// @return The number of bytes written (excluding the null terminator),
///         truncated to fit @p buffer_size if necessary.
int ext_b_symbol_name(const char* namespace_name,
                      const char* name,
                      char* buffer,
                      std::size_t buffer_size);
}
