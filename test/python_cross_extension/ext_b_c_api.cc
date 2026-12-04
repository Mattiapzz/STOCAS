#include "ext_b_c_api.hh"

#include <algorithm>
#include <cstring>
#include <string>

#include <symbol_table/symbol.hh>

extern "C" {

std::size_t ext_b_register(const char* namespace_name, const char* name) {
  return symbol_table::get_symbol(namespace_name, name).id();
}

int ext_b_symbol_name(const char* namespace_name,
                      const char* name,
                      char* buffer,
                      std::size_t buffer_size) {
  const symbol_table::Symbol symbol = symbol_table::get_symbol(namespace_name, name);
  const std::string full_name = symbol_table::symbol_name(symbol);
  const std::size_t to_copy = buffer_size == 0 ? 0 : std::min(full_name.size(), buffer_size - 1);
  if (buffer_size > 0) {
    std::memcpy(buffer, full_name.data(), to_copy);
    buffer[to_copy] = '\0';
  }
  return static_cast<int>(to_copy);
}
}
