#pragma once

#include <atom_core_c_api.hh>
#include <stddef.h>

#include "pattern_core_export.hh"

/// @file
/// @brief Stable C ABI boundary for pattern_core, per CLAUDE.md §9. No C++
/// types cross this boundary; every exported function catches all
/// exceptions internally and returns a status code.
///
/// Reuses `AtomCoreAtom`/`AtomCoreAtomStore` from atom_core's C API
/// directly (see calculus_core_c_api.hh's file comment for the full
/// rationale - same convention: a function that only needs to build into
/// the store an input atom already belongs to takes no separate store
/// parameter).
///
/// Scope (M9-T2): `match()` exposed as a boolean check only -
/// `MatchBindings` (a `Symbol -> AtomView-or-vector<AtomView>` map) isn't
/// serialized across this boundary, a documented, deliberate scope limit
/// (most Python use is "does this match" / "rewrite with this rule", not
/// inspecting the raw substitution map). `replace_all()`/
/// `replace_all_multiple()` and the wildcard-symbol classification helpers
/// are fully exposed, unconditional only.
///
/// `Rule::guard` (pattern_core/rewrite.hh), added in a later pass: a
/// `std::function<bool(const MatchBindings&)>` can't itself cross the C
/// ABI, so it isn't exposed directly. Instead, `pattern_core_replace_all_
/// guarded()`/`pattern_core_replace_all_multiple_guarded()` take a plain
/// C function pointer (`PatternCoreGuardFn`) that this boundary invokes
/// once per candidate match, translating `MatchBindings` into two parallel
/// arrays (wildcard name, bound atom) rather than exposing the map type
/// itself - a further documented scope limit: only `WildcardKind::Single`
/// bindings are visible to the guard (a sequence wildcard's
/// `std::vector<AtomView>` binding has no flat (name, atom) shape, so it is
/// silently omitted from the arrays rather than attempting to encode it;
/// if a rule only uses Single wildcards, as the common case for a guard
/// does, every binding is visible). The callback must not let a C++ or
/// Python exception escape across this boundary (see pattern_core.py's
/// trampoline for how the Python side enforces this).
extern "C" {

/// @brief Status codes returned by every pattern_core_* C API call.
typedef enum PatternCoreStatus {
  kPatternCoreOk = 0,
  kPatternCoreErrorNullArgument = 1,
  /// @brief A caught `std::invalid_argument` (a pattern misusing a
  /// sequence wildcard - see `pattern_core::match`'s contract).
  kPatternCoreErrorInvalidArgument = 2,
  /// @brief A caught `std::runtime_error` (a rule set that never reached a
  /// fixed point within `replace_all_multiple()`'s iteration cap).
  kPatternCoreErrorNonConvergent = 3,
  kPatternCoreErrorUnknown = 4,
} PatternCoreStatus;

/// @brief `pattern_core::WildcardKind` values, as returned by
/// `pattern_core_wildcard_kind`.
typedef enum PatternCoreWildcardKind {
  kPatternCoreWildcardSingle = 0,
  kPatternCoreWildcardAtLeastOne = 1,
  kPatternCoreWildcardAnyCount = 2,
} PatternCoreWildcardKind;

/// @brief Classifies the symbol `namespace_name::name` as a wildcard, or not.
/// @param namespace_name The symbol's namespace.
/// @param name The symbol's name within that namespace.
/// @param out_is_wildcard Receives 1 if it's a wildcard of any kind, 0 otherwise.
/// @param out_kind Receives the `PatternCoreWildcardKind` if @p out_is_wildcard is 1.
/// @return kPatternCoreOk on success, an error code otherwise.
PATTERN_CORE_EXPORT PatternCoreStatus pattern_core_wildcard_kind(const char* namespace_name,
                                                                 const char* name,
                                                                 int* out_is_wildcard,
                                                                 int* out_kind);

/// @brief Checks whether @p pattern structurally matches @p target (see
/// `pattern_core::match`'s per-`AtomTag` contract) - a boolean result
/// only; the substitution map isn't exposed (see this file's comment).
/// @param pattern The pattern to match, possibly containing wildcards.
/// @param target The concrete atom to match against.
/// @param out_matched Receives 1 if @p pattern matches @p target, 0 otherwise.
/// @return kPatternCoreOk on success, an error code otherwise.
/// @throws (mapped to kPatternCoreErrorInvalidArgument) if @p pattern
///         misuses a sequence wildcard.
PATTERN_CORE_EXPORT PatternCoreStatus pattern_core_match(AtomCoreAtom pattern,
                                                         AtomCoreAtom target,
                                                         int* out_matched);

/// @brief A single bottom-up `replace_all()` pass of `pattern ->
/// replacement` over @p target (built into @p target's own store) -
/// unconditional (no guard; see this file's comment).
/// @param pattern The rule's pattern.
/// @param replacement The rule's replacement template.
/// @param target The atom to rewrite.
/// @param out_atom Receives the rewritten atom on success.
/// @return kPatternCoreOk on success, an error code otherwise.
/// @throws (mapped to kPatternCoreErrorInvalidArgument) if @p pattern or
///         @p replacement misuses a sequence wildcard, or @p replacement
///         references a wildcard absent from a successful match.
PATTERN_CORE_EXPORT PatternCoreStatus pattern_core_replace_all(AtomCoreAtom pattern,
                                                               AtomCoreAtom replacement,
                                                               AtomCoreAtom target,
                                                               AtomCoreAtom* out_atom);

/// @brief Repeatedly applies `pattern_core_replace_all`'s rule until a
/// fixed point or @p max_iterations passes have run.
/// @param pattern The rule's pattern.
/// @param replacement The rule's replacement template.
/// @param target The atom to rewrite.
/// @param max_iterations The iteration cap.
/// @param out_atom Receives the converged, fully-rewritten atom on success.
/// @return kPatternCoreOk on success, an error code otherwise.
/// @throws (mapped to kPatternCoreErrorNonConvergent) if @p max_iterations
///         passes complete without reaching a fixed point.
PATTERN_CORE_EXPORT PatternCoreStatus pattern_core_replace_all_multiple(AtomCoreAtom pattern,
                                                                        AtomCoreAtom replacement,
                                                                        AtomCoreAtom target,
                                                                        size_t max_iterations,
                                                                        AtomCoreAtom* out_atom);

/// @brief Guard callback for a conditional rule (see
/// pattern_core_replace_all_guarded()/pattern_core_replace_all_multiple_
/// guarded()). Invoked once per candidate match, after a structural match
/// succeeds but before the rewrite is applied - mirrors `Rule::guard`'s own
/// contract (pattern_core/rewrite.hh), translated across the C ABI.
/// @param user_data Opaque pointer passed through unchanged from the
///        guarded call that triggered this match.
/// @param binding_names Array of @p binding_count fully-qualified
///        `"namespace::name"` strings, one per `WildcardKind::Single`
///        wildcard this match bound (a sequence wildcard's bound list has
///        no flat (name, atom) shape and is omitted - see this file's
///        comment). Valid only for the duration of this call.
/// @param binding_atoms Array of @p binding_count atoms, parallel to
///        @p binding_names: `binding_atoms[i]` is the atom bound to
///        `binding_names[i]`. Valid only for the duration of this call -
///        do not retain these values past the callback's return.
/// @param binding_count Number of entries in @p binding_names/
///        @p binding_atoms.
/// @return Non-zero to accept the match, zero to reject it (matching then
///         continues searching, same as a structural mismatch). Must not
///         let a C++ or Python exception escape across this boundary.
typedef int (*PatternCoreGuardFn)(void* user_data,
                                  const char* const* binding_names,
                                  const AtomCoreAtom* binding_atoms,
                                  size_t binding_count);

/// @brief Same as pattern_core_replace_all(), but the match is only
/// accepted if @p guard returns non-zero for it (see PatternCoreGuardFn).
/// @param pattern The rule's pattern.
/// @param replacement The rule's replacement template.
/// @param target The atom to rewrite.
/// @param guard The guard callback; a null pointer accepts every
///        structural match (equivalent to pattern_core_replace_all()).
/// @param user_data Opaque pointer forwarded unchanged to every @p guard
///        invocation.
/// @param out_atom Receives the rewritten atom on success.
/// @return kPatternCoreOk on success, an error code otherwise.
/// @throws (mapped to kPatternCoreErrorInvalidArgument) if @p pattern or
///         @p replacement misuses a sequence wildcard, or @p replacement
///         references a wildcard absent from a successful match.
PATTERN_CORE_EXPORT PatternCoreStatus pattern_core_replace_all_guarded(AtomCoreAtom pattern,
                                                                       AtomCoreAtom replacement,
                                                                       AtomCoreAtom target,
                                                                       PatternCoreGuardFn guard,
                                                                       void* user_data,
                                                                       AtomCoreAtom* out_atom);

/// @brief Same as pattern_core_replace_all_multiple(), but the match is
/// only accepted if @p guard returns non-zero for it (see
/// PatternCoreGuardFn).
/// @param pattern The rule's pattern.
/// @param replacement The rule's replacement template.
/// @param target The atom to rewrite.
/// @param guard The guard callback; a null pointer accepts every
///        structural match (equivalent to
///        pattern_core_replace_all_multiple()).
/// @param user_data Opaque pointer forwarded unchanged to every @p guard
///        invocation.
/// @param max_iterations The iteration cap.
/// @param out_atom Receives the converged, fully-rewritten atom on success.
/// @return kPatternCoreOk on success, an error code otherwise.
/// @throws (mapped to kPatternCoreErrorNonConvergent) if @p max_iterations
///         passes complete without reaching a fixed point.
PATTERN_CORE_EXPORT PatternCoreStatus
pattern_core_replace_all_multiple_guarded(AtomCoreAtom pattern,
                                          AtomCoreAtom replacement,
                                          AtomCoreAtom target,
                                          PatternCoreGuardFn guard,
                                          void* user_data,
                                          size_t max_iterations,
                                          AtomCoreAtom* out_atom);
}
