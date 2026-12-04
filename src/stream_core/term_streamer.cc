#include <array>
#include <cstddef>
#include <ios>
#include <istream>
#include <ostream>
#include <stdexcept>
#include <string>
#include <vector>

#include <numerica_core/big_int.hh>
#include <numerica_core/rational.hh>
#include <stream_core/term_streamer.hh>
#include <symbol_table/symbol.hh>

namespace stream_core {

namespace {

using atom_core::Atom;
using atom_core::AtomStore;
using atom_core::AtomTag;
using atom_core::AtomView;

enum class WireTag : std::uint8_t { Num = 0, Var = 1, Add = 2, Mul = 3, Pow = 4, Fun = 5 };

void write_u32(std::ostream& out, std::uint32_t value) {
  const std::array<char, 4> bytes{static_cast<char>(value & 0xFFU),
                                  static_cast<char>((value >> 8U) & 0xFFU),
                                  static_cast<char>((value >> 16U) & 0xFFU),
                                  static_cast<char>((value >> 24U) & 0xFFU)};
  out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

void write_string(std::ostream& out, const std::string& value) {
  write_u32(out, static_cast<std::uint32_t>(value.size()));
  out.write(value.data(), static_cast<std::streamsize>(value.size()));
}

void write_term(std::ostream& out, AtomView node) {
  switch (node.tag()) {
    case AtomTag::Num: {
      out.put(static_cast<char>(WireTag::Num));
      write_string(out, node.as_num().numerator().to_string());
      write_string(out, node.as_num().denominator().to_string());
      return;
    }
    case AtomTag::Var: {
      out.put(static_cast<char>(WireTag::Var));
      write_string(out, symbol_table::symbol_name(node.as_var()));
      return;
    }
    case AtomTag::Pow: {
      out.put(static_cast<char>(WireTag::Pow));
      write_term(out, node.child(0));
      write_term(out, node.child(1));
      return;
    }
    case AtomTag::Add:
    case AtomTag::Mul: {
      out.put(static_cast<char>(node.tag() == AtomTag::Add ? WireTag::Add : WireTag::Mul));
      write_u32(out, static_cast<std::uint32_t>(node.child_count()));
      for (std::size_t i = 0; i < node.child_count(); ++i) {
        write_term(out, node.child(i));
      }
      return;
    }
    case AtomTag::Fun: {
      out.put(static_cast<char>(WireTag::Fun));
      write_string(out, symbol_table::symbol_name(node.function_head()));
      write_u32(out, static_cast<std::uint32_t>(node.child_count()));
      for (std::size_t i = 0; i < node.child_count(); ++i) {
        write_term(out, node.child(i));
      }
      return;
    }
  }
}

[[nodiscard]] std::uint32_t read_u32(std::istream& in) {
  std::array<char, 4> bytes{};
  in.read(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  if (!in || in.gcount() != static_cast<std::streamsize>(bytes.size())) {
    throw std::invalid_argument(
        "stream_core: truncated stream (expected a 4-byte length/count field)");
  }
  return static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[0])) |
         (static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[1])) << 8U) |
         (static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[2])) << 16U) |
         (static_cast<std::uint32_t>(static_cast<unsigned char>(bytes[3])) << 24U);
}

[[nodiscard]] std::string read_string(std::istream& in) {
  const std::uint32_t length = read_u32(in);
  if (length > kMaxFieldLength) {
    throw std::invalid_argument("stream_core: string field exceeds kMaxFieldLength");
  }
  std::string value(length, '\0');
  if (length > 0) {
    in.read(value.data(), static_cast<std::streamsize>(length));
    if (!in || static_cast<std::uint32_t>(in.gcount()) != length) {
      throw std::invalid_argument("stream_core: truncated stream (string field)");
    }
  }
  return value;
}

[[nodiscard]] symbol_table::Symbol read_symbol(std::istream& in) {
  const std::string qualified = read_string(in);
  const std::size_t separator = qualified.find("::");
  if (separator == std::string::npos) {
    throw std::invalid_argument("stream_core: malformed symbol name '" + qualified +
                                "' (expected 'namespace::name')");
  }
  return symbol_table::get_symbol(qualified.substr(0, separator), qualified.substr(separator + 2));
}

[[nodiscard]] std::vector<Atom> read_children(AtomStore& store, std::istream& in);

[[nodiscard]] Atom read_term(AtomStore& store, std::istream& in) {
  const int tag_byte = in.get();
  if (tag_byte == std::char_traits<char>::eof()) {
    throw std::invalid_argument("stream_core: truncated stream (expected a term tag byte)");
  }
  switch (static_cast<WireTag>(tag_byte)) {
    case WireTag::Num: {
      numerica_core::BigInt numerator(read_string(in));
      numerica_core::BigInt denominator(read_string(in));
      return store.num(numerica_core::Rational(numerator, denominator));
    }
    case WireTag::Var:
      return store.var(read_symbol(in));
    case WireTag::Pow: {
      Atom base = read_term(store, in);
      Atom exponent = read_term(store, in);
      return store.pow(base, exponent);
    }
    case WireTag::Add:
      return store.add(read_children(store, in));
    case WireTag::Mul:
      return store.mul(read_children(store, in));
    case WireTag::Fun: {
      symbol_table::Symbol head = read_symbol(in);
      return store.fun(head, read_children(store, in));
    }
  }
  throw std::invalid_argument("stream_core: unknown term tag byte");
}

std::vector<Atom> read_children(AtomStore& store, std::istream& in) {
  const std::uint32_t count = read_u32(in);
  if (count > kMaxFieldLength) {
    throw std::invalid_argument("stream_core: child count exceeds kMaxFieldLength");
  }
  std::vector<Atom> children;
  children.reserve(count);
  for (std::uint32_t i = 0; i < count; ++i) {
    children.push_back(read_term(store, in));
  }
  return children;
}

} // namespace

TermWriter::TermWriter(const std::filesystem::path& path)
  : out_(path, std::ios::binary | std::ios::trunc) {
  if (!out_) {
    throw std::invalid_argument("stream_core::TermWriter: cannot open '" + path.string() +
                                "' for writing");
  }
}

void TermWriter::write(AtomView term) {
  write_term(out_, term);
}

TermReader::TermReader(const std::filesystem::path& path) : in_(path, std::ios::binary) {
  if (!in_) {
    throw std::invalid_argument("stream_core::TermReader: cannot open '" + path.string() +
                                "' for reading");
  }
}

std::optional<Atom> TermReader::next(AtomStore& store) {
  if (in_.peek() == std::char_traits<char>::eof()) {
    return std::nullopt;
  }
  return read_term(store, in_);
}

} // namespace stream_core
