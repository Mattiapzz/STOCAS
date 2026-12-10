#include "ext_a_c_api.hh"

#include <symbol_table/symbol.hh>

extern "C" {

std::size_t ext_a_register(const char* namespace_name, const char* name) {
  return symbol_table::get_symbol(namespace_name, name).id();
}
}
