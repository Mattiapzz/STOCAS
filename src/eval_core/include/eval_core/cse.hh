#pragma once

#include <vector>

#include <atom_core/atom.hh>
#include <eval_core/interpreter.hh>
#include <symbol_table/symbol.hh>

/// @file
/// @brief Common-subexpression elimination (M8-T2): `compile_with_cse()` is
/// a drop-in alternative to `compile()` that avoids recompiling (and
/// re-executing) a subexpression that occurs more than once.
///
/// Finding the duplicates is nearly free: `atom_core::AtomStore` already
/// hash-conses (M3-T1) - two structurally identical subexpressions built
/// anywhere in the same store are *already the same arena node* (same
/// `AtomView::arena_index()`), so detecting "does this subexpression recur"
/// is an arena-index visit count, not a second structural-equality pass.
///
/// Algorithm: a first traversal counts how many times each arena index is
/// reached (a DAG, since hash-consing means an `Atom` tree can legitimately
/// share a child between multiple parents); a second traversal compiles as
/// `compile()` does, except a composite node (`Add`/`Mul`/`Pow`/`Fun`)
/// visited more than once is compiled exactly once - its result is cached
/// into a new bytecode "slot" (`OpCode::StoreSlot`, right after the node's
/// own instructions, non-destructively) and every later occurrence emits a
/// cheap `OpCode::LoadSlot` instead of repeating the whole subtree. `Num`/
/// `Var` leaves are never cached - they're already O(1) to (re)compile, so
/// caching them would only add overhead, not remove it.
namespace eval_core {

/// @brief Compiles @p expr into a `Program` with common subexpressions
/// eliminated (see this file's comment). Semantically identical to
/// `compile(expr, variables)` for every input - only the instruction
/// sequence and `Program::num_slots()` differ.
/// @param expr The expression to compile.
/// @param variables The input variable order; every `Var` leaf in @p expr
///        must appear in this list.
/// @return The compiled program.
/// @throws std::invalid_argument if @p expr references a `Var` not present
///         in @p variables, or a `Fun` call that isn't unary or whose head
///         has no registered builtin (see `register_builtin_function()`).
[[nodiscard]] Program compile_with_cse(atom_core::AtomView expr,
                                       std::vector<symbol_table::Symbol> variables);

} // namespace eval_core
