"""M9-T3: the direct regression test for M2-T5's decision.

atom_core_c_api and calculus_core_c_api are two separate Python extension
modules (two distinct .so/.dylib/.dll files, mirroring the original
symbolica.core + symbolica.community.example split) that both link against
symbol_table. calculus_core registers its built-in derivative hooks (for
`sin`, `cos`, ...) keyed by `symbol_table::Symbol` at its own static-init
time, inside calculus_core_c_api's shared library; atom_core's parser
resolves `sin` to a `Symbol` independently, inside atom_core_c_api's shared
library. `derivative()` only succeeds if those two independently-produced
Symbol values for "sin" are the *same* value - i.e. if the two extension
modules are sharing one `symbol_table` singleton, not each holding a private
copy.

This is exactly the bug found empirically during M9-T2 (see roadmap.md's
M2-T5 addendum, dated 2026-12-04): before `symbol_table` was forced to
`add_library(symbol_table SHARED ...)`, each `*_c_api.so` statically
embedded its own copy of the singleton, so `calculus_core.derivative(sin(x))`
silently returned 0 instead of raising or differentiating correctly - a
Symbol minted by atom_core_c_api's copy of the table never matched the hook
key minted by calculus_core_c_api's copy, even though both were
"sin" in the same namespace with the same string content.

If this test ever starts failing again, the regression is in M2-T5's
shared-library decision (src/symbol_table/CMakeLists.txt), not here.
"""

from atom_core import AtomStore
from calculus_core import CalculusCoreInvalidArgumentError, derivative


def test_builtin_hook_registered_in_one_extension_resolves_against_symbol_from_another() -> None:
    # calculus_core_c_api registers this hook's key as symbol_table::get_symbol
    # ("calculus_core", "sin") at its own static-init time (derivative.cc); the
    # "sin" Fun head below is resolved independently, by atom_core_c_api's
    # parser, under the same ("calculus_core", "sin") namespace/name pair - the
    # two must be the identical Symbol for the hook lookup to succeed.
    with AtomStore() as store:
        expr = store.parse("sin(x)", "calculus_core")
        deriv = derivative(expr, "calculus_core", "x")
        normalized = store.normalize(deriv)
        assert str(normalized) == "cos(x)"


def test_second_builtin_hook_also_resolves() -> None:
    with AtomStore() as store:
        expr = store.parse("cos(x)", "calculus_core")
        deriv = derivative(expr, "calculus_core", "x")
        normalized = store.normalize(deriv)
        assert str(normalized) == "-1 * sin(x)"


def test_unregistered_function_still_raises() -> None:
    # Guards against a vacuous pass: if symbol identity were broken in the
    # *other* direction (everything spuriously "matches"), this would wrongly
    # succeed instead of raising.
    with AtomStore() as store:
        expr = store.fun("calculus_core", "not_a_real_hook", [store.var("calculus_core", "x")])
        try:
            derivative(expr, "calculus_core", "x")
            raised = False
        except CalculusCoreInvalidArgumentError:
            raised = True
        assert raised
