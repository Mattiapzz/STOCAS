#pragma once

#include <stddef.h>
#include <stdint.h>

#include "atom_core_export.hh"

/// @file
/// @brief Stable C ABI boundary for atom_core, per CLAUDE.md §9. No C++
/// types cross this boundary; every exported function catches all
/// exceptions internally and returns a status code.
///
/// Scope (M9-T1): expression construction (`Num`/`Var`/`Add`/`Mul`/`Pow`/
/// `Fun`), `parse()`/`print()`/`normalize()`, structural introspection and
/// equality. `AtomCoreAtom` is a plain value (an opaque store pointer plus
/// an arena index) mirroring `atom_core::AtomView`'s own representation -
/// not a separately-allocated handle, so there is no per-atom free: every
/// atom lives for as long as the `AtomCoreAtomStore` that owns its arena
/// does (same lifetime model as the C++ API). Builder functions that
/// intern a *new* node take an explicit `AtomCoreAtomStore*`; functions
/// that only read an existing atom don't, since an `AtomCoreAtom` already
/// carries its own originating store.
///
/// Arbitrary-precision `Num` values: only `int64_t` numerator/denominator
/// construction is exposed here (`atom_core_num_from_int64`/
/// `_from_fraction`) - full `BigInt`-range construction/inspection via
/// decimal strings is an explicit, documented deferral to a follow-up task
/// (mirrors other modules' documented scope deferrals), not a silent gap.
extern "C" {

/// @brief Status codes returned by every atom_core_* C API call. Each
/// documented C++ exception type the underlying call can throw maps to a
/// distinct, non-`kAtomCoreOk` code (never collapsed to one generic
/// "error" value) so a Python caller can distinguish e.g. a bad index
/// from a malformed parse.
typedef enum AtomCoreStatus {
  kAtomCoreOk = 0,
  kAtomCoreErrorNullArgument = 1,
  /// @brief A caught `std::invalid_argument` (e.g. a parse error, a
  /// mismatched builder argument count).
  kAtomCoreErrorInvalidArgument = 2,
  /// @brief A caught `std::out_of_range` (e.g. a bad child/argument
  /// index, or an `AtomCoreAtom` whose index isn't valid in its store).
  kAtomCoreErrorOutOfRange = 3,
  /// @brief A caught `std::logic_error` (e.g. `as_num`/`as_var`/
  /// `function_head` called on an atom of the wrong `AtomTag`).
  kAtomCoreErrorLogic = 4,
  kAtomCoreErrorUnknown = 5,
} AtomCoreStatus;

/// @brief Opaque handle to an `atom_core::AtomStore` arena.
typedef struct AtomCoreAtomStore AtomCoreAtomStore;

/// @brief A lightweight, copyable reference to a node interned in some
/// `AtomCoreAtomStore`'s arena - the C-ABI mirror of `atom_core::AtomView`.
/// Only meaningful for as long as the `AtomCoreAtomStore` it came from is
/// still alive; using one after its store has been freed is undefined
/// behavior (same contract as the C++ `AtomView` type it mirrors).
typedef struct AtomCoreAtom {
  const void* store; ///< The originating AtomCoreAtomStore's arena (opaque).
  uint32_t index;    ///< The arena index within that store.
} AtomCoreAtom;

/// @brief `atom_core::AtomTag` values, as returned by `atom_core_tag`.
typedef enum AtomCoreAtomTag {
  kAtomCoreTagNum = 0,
  kAtomCoreTagVar = 1,
  kAtomCoreTagAdd = 2,
  kAtomCoreTagMul = 3,
  kAtomCoreTagPow = 4,
  kAtomCoreTagFun = 5,
} AtomCoreAtomTag;

/// @brief Creates a new, empty arena.
/// @param out_store Receives the owning handle on success. Caller must
///        release it with atom_core_atom_store_free().
/// @return kAtomCoreOk on success, an error code otherwise.
ATOM_CORE_EXPORT AtomCoreStatus atom_core_atom_store_create(AtomCoreAtomStore** out_store);

/// @brief Releases a handle obtained from atom_core_atom_store_create(),
/// and every `AtomCoreAtom` referencing it. Passing nullptr is a no-op.
/// @param store The handle to free.
ATOM_CORE_EXPORT void atom_core_atom_store_free(AtomCoreAtomStore* store);

/// @brief Node count currently held by @p store (diagnostics only).
/// @param store The arena to query.
/// @param out_count Receives the node count on success.
/// @return kAtomCoreOk on success, an error code otherwise.
ATOM_CORE_EXPORT AtomCoreStatus atom_core_node_count(const AtomCoreAtomStore* store,
                                                     size_t* out_count);

/// @brief Interns a numeric leaf `value` (an integer).
/// @param store The arena to intern into.
/// @param value The integer value.
/// @param out_atom Receives the new atom on success.
/// @return kAtomCoreOk on success, an error code otherwise.
ATOM_CORE_EXPORT AtomCoreStatus atom_core_num_from_int64(AtomCoreAtomStore* store,
                                                         int64_t value,
                                                         AtomCoreAtom* out_atom);

/// @brief Interns a numeric leaf `numerator / denominator`, auto-reduced.
/// @param store The arena to intern into.
/// @param numerator The numerator.
/// @param denominator The denominator.
/// @param out_atom Receives the new atom on success.
/// @return kAtomCoreOk on success, an error code otherwise.
/// @throws (mapped to kAtomCoreErrorInvalidArgument) if @p denominator is zero.
ATOM_CORE_EXPORT AtomCoreStatus atom_core_num_from_fraction(AtomCoreAtomStore* store,
                                                            int64_t numerator,
                                                            int64_t denominator,
                                                            AtomCoreAtom* out_atom);

/// @brief Interns a variable leaf, registering (or resolving) the symbol
/// `namespace_name::name` in the global symbol table.
/// @param store The arena to intern into.
/// @param namespace_name The symbol's namespace.
/// @param name The symbol's name within that namespace.
/// @param out_atom Receives the new atom on success.
/// @return kAtomCoreOk on success, an error code otherwise.
ATOM_CORE_EXPORT AtomCoreStatus atom_core_var(AtomCoreAtomStore* store,
                                              const char* namespace_name,
                                              const char* name,
                                              AtomCoreAtom* out_atom);

/// @brief Builds a canonicalized sum of @p terms.
/// @param store The arena to intern into; every entry of @p terms must
///        belong to it.
/// @param terms The terms to sum.
/// @param count Number of entries in @p terms; must be nonzero.
/// @param out_atom Receives the new atom on success.
/// @return kAtomCoreOk on success, an error code otherwise.
/// @throws (mapped to kAtomCoreErrorInvalidArgument) if any entry of
///         @p terms doesn't belong to @p store.
ATOM_CORE_EXPORT AtomCoreStatus atom_core_add(AtomCoreAtomStore* store,
                                              const AtomCoreAtom* terms,
                                              size_t count,
                                              AtomCoreAtom* out_atom);

/// @brief Builds a canonicalized product of @p factors.
/// @param store The arena to intern into; every entry of @p factors must
///        belong to it.
/// @param factors The factors to multiply.
/// @param count Number of entries in @p factors; must be nonzero.
/// @param out_atom Receives the new atom on success.
/// @return kAtomCoreOk on success, an error code otherwise.
/// @throws (mapped to kAtomCoreErrorInvalidArgument) if any entry of
///         @p factors doesn't belong to @p store.
ATOM_CORE_EXPORT AtomCoreStatus atom_core_mul(AtomCoreAtomStore* store,
                                              const AtomCoreAtom* factors,
                                              size_t count,
                                              AtomCoreAtom* out_atom);

/// @brief Builds `base ^ exponent`.
/// @param store The arena to intern into; @p base and @p exponent must
///        belong to it.
/// @param base The base.
/// @param exponent The exponent.
/// @param out_atom Receives the new atom on success.
/// @return kAtomCoreOk on success, an error code otherwise.
/// @throws (mapped to kAtomCoreErrorInvalidArgument) if @p base or
///         @p exponent doesn't belong to @p store.
ATOM_CORE_EXPORT AtomCoreStatus atom_core_pow(AtomCoreAtomStore* store,
                                              AtomCoreAtom base,
                                              AtomCoreAtom exponent,
                                              AtomCoreAtom* out_atom);

/// @brief Builds a function call `namespace_name::head_name(args...)`.
/// @param store The arena to intern into; every entry of @p args must
///        belong to it.
/// @param namespace_name The function head symbol's namespace.
/// @param head_name The function head symbol's name within that namespace.
/// @param args The call's arguments, in order.
/// @param count Number of entries in @p args (zero is allowed).
/// @param out_atom Receives the new atom on success.
/// @return kAtomCoreOk on success, an error code otherwise.
/// @throws (mapped to kAtomCoreErrorInvalidArgument) if any entry of
///         @p args doesn't belong to @p store.
ATOM_CORE_EXPORT AtomCoreStatus atom_core_fun(AtomCoreAtomStore* store,
                                              const char* namespace_name,
                                              const char* head_name,
                                              const AtomCoreAtom* args,
                                              size_t count,
                                              AtomCoreAtom* out_atom);

/// @brief Parses @p expression (see atom_core::parse()'s grammar) into
/// @p store, registering new identifiers under @p namespace_name.
/// @param store The arena to intern into.
/// @param expression The source text to parse.
/// @param namespace_name The symbol-table namespace identifiers resolve into.
/// @param out_atom Receives the parsed atom on success.
/// @return kAtomCoreOk on success, an error code otherwise.
/// @throws (mapped to kAtomCoreErrorInvalidArgument) on any syntax error.
ATOM_CORE_EXPORT AtomCoreStatus atom_core_parse(AtomCoreAtomStore* store,
                                                const char* expression,
                                                const char* namespace_name,
                                                AtomCoreAtom* out_atom);

/// @brief Builds the normalized (flattened, constant-folded, like-terms-
/// combined) form of @p atom into @p store.
/// @param store The arena to build the result in (@p atom may belong to
///        any store - normalize() only reads from it).
/// @param atom The atom to normalize.
/// @param out_atom Receives the normalized atom on success.
/// @return kAtomCoreOk on success, an error code otherwise.
ATOM_CORE_EXPORT AtomCoreStatus atom_core_normalize(AtomCoreAtomStore* store,
                                                    AtomCoreAtom atom,
                                                    AtomCoreAtom* out_atom);

/// @brief Renders @p atom's canonical string form into a caller-owned
/// buffer (truncated to fit @p buffer_size if necessary, like
/// atom_core_as_num_string/atom_core_as_var_name below).
/// @param atom The atom to print.
/// @param buffer Destination buffer.
/// @param buffer_size Size of @p buffer in bytes.
/// @param out_written Receives the number of bytes written (excluding the
///        null terminator), truncated to fit @p buffer_size if necessary.
/// @return kAtomCoreOk on success, an error code otherwise.
ATOM_CORE_EXPORT AtomCoreStatus atom_core_print(AtomCoreAtom atom,
                                                char* buffer,
                                                unsigned buffer_size,
                                                unsigned* out_written);

/// @brief @p atom's `AtomTag`.
/// @param atom The atom to query.
/// @param out_tag Receives the tag (an `AtomCoreAtomTag` value) on success.
/// @return kAtomCoreOk on success, an error code otherwise.
ATOM_CORE_EXPORT AtomCoreStatus atom_core_tag(AtomCoreAtom atom, int* out_tag);

/// @brief Child count for Add/Mul/Pow/Fun; 0 for Num/Var.
/// @param atom The atom to query.
/// @param out_count Receives the child count on success.
/// @return kAtomCoreOk on success, an error code otherwise.
ATOM_CORE_EXPORT AtomCoreStatus atom_core_child_count(AtomCoreAtom atom, size_t* out_count);

/// @brief @p atom's child at @p index.
/// @param atom The atom to query.
/// @param index The child index.
/// @param out_child Receives the child atom on success.
/// @return kAtomCoreOk on success, an error code otherwise.
/// @throws (mapped to kAtomCoreErrorOutOfRange) if @p index >= child count.
ATOM_CORE_EXPORT AtomCoreStatus atom_core_child(AtomCoreAtom atom,
                                                size_t index,
                                                AtomCoreAtom* out_child);

/// @brief @p atom's numeric value as an exact base-10 string (`"n"` or
/// `"n/d"`, matching `numerica_core::Rational::to_string()`'s format).
/// @param atom The atom to query.
/// @param buffer Destination buffer.
/// @param buffer_size Size of @p buffer in bytes.
/// @param out_written Receives the number of bytes written (excluding the
///        null terminator), truncated to fit @p buffer_size if necessary.
/// @return kAtomCoreOk on success, an error code otherwise.
/// @throws (mapped to kAtomCoreErrorLogic) if @p atom isn't a Num.
ATOM_CORE_EXPORT AtomCoreStatus atom_core_as_num_string(AtomCoreAtom atom,
                                                        char* buffer,
                                                        unsigned buffer_size,
                                                        unsigned* out_written);

/// @brief @p atom's numeric value, rounded to the nearest double.
/// @param atom The atom to query.
/// @param out_value Receives the value on success.
/// @return kAtomCoreOk on success, an error code otherwise.
/// @throws (mapped to kAtomCoreErrorLogic) if @p atom isn't a Num.
ATOM_CORE_EXPORT AtomCoreStatus atom_core_as_num_double(AtomCoreAtom atom, double* out_value);

/// @brief @p atom's variable symbol's fully-qualified `"namespace::name"`.
/// @param atom The atom to query.
/// @param buffer Destination buffer.
/// @param buffer_size Size of @p buffer in bytes.
/// @param out_written Receives the number of bytes written (excluding the
///        null terminator), truncated to fit @p buffer_size if necessary.
/// @return kAtomCoreOk on success, an error code otherwise.
/// @throws (mapped to kAtomCoreErrorLogic) if @p atom isn't a Var.
ATOM_CORE_EXPORT AtomCoreStatus atom_core_as_var_name(AtomCoreAtom atom,
                                                      char* buffer,
                                                      unsigned buffer_size,
                                                      unsigned* out_written);

/// @brief @p atom's function head symbol's fully-qualified `"namespace::name"`.
/// @param atom The atom to query.
/// @param buffer Destination buffer.
/// @param buffer_size Size of @p buffer in bytes.
/// @param out_written Receives the number of bytes written (excluding the
///        null terminator), truncated to fit @p buffer_size if necessary.
/// @return kAtomCoreOk on success, an error code otherwise.
/// @throws (mapped to kAtomCoreErrorLogic) if @p atom isn't a Fun.
ATOM_CORE_EXPORT AtomCoreStatus atom_core_function_head_name(AtomCoreAtom atom,
                                                             char* buffer,
                                                             unsigned buffer_size,
                                                             unsigned* out_written);

/// @brief Structural equality (see `AtomView::operator==`) - works across
/// atoms from different stores.
/// @param a The first atom.
/// @param b The second atom.
/// @param out_equal Receives 1 if structurally equal, 0 otherwise.
/// @return kAtomCoreOk on success, an error code otherwise.
ATOM_CORE_EXPORT AtomCoreStatus atom_core_atoms_equal(AtomCoreAtom a,
                                                      AtomCoreAtom b,
                                                      int* out_equal);
}
