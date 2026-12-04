#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>

#include <atom_core/atom.hh>

/// @file
/// @brief Disk-backed term streaming (M7-T1): `TermWriter`/`TermReader`
/// serialize `Atom` terms to/from a simple length-prefixed binary format,
/// one term at a time - the "out-of-core" primitive later `eval_core`-scale
/// (CERN-scale, millions-of-terms) processing and M7-T2's parallel map/
/// reduce are built on. Two focused types rather than one bidirectional
/// `TermStreamer` class, since open-for-write and open-for-read are
/// different, non-overlapping use modes.
///
/// Wire format per term (recursive): one tag byte, then:
///  - `Num`: numerator and denominator, each a length-prefixed base-10
///    string (`numerica_core::BigInt::to_string()`/`BigInt(std::string)`).
///  - `Var`: a length-prefixed fully-qualified `"namespace::name"` string
///    (`symbol_table::symbol_name()`), re-resolved via `get_symbol()` on
///    read - this makes a stream portable across process runs (a `Symbol`'s
///    raw id is only meaningful within the process that minted it; the
///    qualified name is not).
///  - `Add`/`Mul`: a 4-byte child count, then that many terms.
///  - `Pow`: exactly two terms (base, then exponent) - no count prefix.
///  - `Fun`: the function head (same encoding as `Var`'s symbol), a 4-byte
///    child count, then that many terms.
///
/// All multi-byte integers are 4-byte little-endian, written/read
/// byte-by-byte (not via a raw struct read) so the format doesn't depend on
/// host endianness. A stream is simply a back-to-back sequence of these
/// per-term encodings; `TermReader::next()` reads one at a time and never
/// buffers more than a single field's worth of bytes, so processing a
/// stream of N terms needs memory for one term at a time, not all N -
/// the actual "chunked reads, configurable memory budget" property this
/// task calls for (bounded by a single term's own size, not the stream's).
///
/// Every length-prefixed field (a string's byte length, or a child count)
/// is capped at `kMaxFieldLength` - guards against a corrupt or malicious
/// stream using a forged, huge length prefix to force an out-of-memory
/// allocation attempt (the fuzz-harness failure mode this project has hit
/// before in other modules - see `atom_core::parse`'s and
/// `pattern_core::match`'s fuzzing notes) rather than a clean, documented
/// error.
namespace stream_core {

/// @brief Upper bound on any single length-prefixed field (a string's byte
/// length, or an `Add`/`Mul`/`Fun` child count) accepted from a stream.
inline constexpr std::uint32_t kMaxFieldLength = 1U << 20; // 1 MiB / ~1M children

/// @brief Appends terms to a disk-backed binary file, one at a time.
class TermWriter {
public:
  /// @brief Opens (truncating) @p path for writing.
  /// @param path The file to write to.
  /// @throws std::invalid_argument if @p path can't be opened for writing.
  explicit TermWriter(const std::filesystem::path& path);

  /// @brief Appends @p term to the stream.
  /// @param term The term to serialize.
  void write(atom_core::AtomView term);

private:
  std::ofstream out_;
};

/// @brief Reads terms back from a binary file written by `TermWriter`, one
/// at a time.
class TermReader {
public:
  /// @brief Opens @p path for reading.
  /// @param path The file to read from.
  /// @throws std::invalid_argument if @p path can't be opened for reading.
  explicit TermReader(const std::filesystem::path& path);

  /// @brief Reads and deserializes the next term.
  /// @param store The arena the term is interned into.
  /// @return The next term, or `std::nullopt` at a clean end of stream.
  /// @throws std::invalid_argument if the stream is truncated/corrupt (an
  ///         unknown tag byte, a length-prefixed field exceeding
  ///         `kMaxFieldLength`, or fewer bytes available than a field
  ///         declares) or a `Var`/`Fun` symbol string isn't of the form
  ///         `"namespace::name"`.
  [[nodiscard]] std::optional<atom_core::Atom> next(atom_core::AtomStore& store);

private:
  std::ifstream in_;
};

} // namespace stream_core
