from typing import Dict

import pytest
from atom_core import Atom, AtomStore
from pattern_core import (
    PatternCoreNonConvergentError,
    match,
    replace_all,
    replace_all_guarded,
    replace_all_multiple,
    replace_all_multiple_guarded,
    wildcard_kind,
)


def test_wildcard_kind_classification() -> None:
    assert wildcard_kind("pattern_core_py_tests", "x_") == "Single"
    assert wildcard_kind("pattern_core_py_tests", "x__") == "AtLeastOne"
    assert wildcard_kind("pattern_core_py_tests", "x___") == "AnyCount"
    assert wildcard_kind("pattern_core_py_tests", "x") is None


def test_match_literal_and_wildcard() -> None:
    with AtomStore() as store:
        pattern = store.parse("f(x_)", "pattern_core_py_tests")
        target_match = store.parse("f(1)", "pattern_core_py_tests")
        target_no_match = store.parse("g(1)", "pattern_core_py_tests")

        assert match(pattern, target_match) is True
        assert match(pattern, target_no_match) is False


def test_replace_all_single_pass() -> None:
    with AtomStore() as store:
        pattern = store.parse("f(x_)", "pattern_core_py_tests")
        replacement = store.parse("x_ + 1", "pattern_core_py_tests")
        target = store.parse("f(f(2))", "pattern_core_py_tests")

        result = replace_all(pattern, replacement, target)
        # One bottom-up pass: inner f(2) -> 2+1, outer f(...) -> (2+1)+1,
        # the freshly substituted outer replacement isn't re-matched;
        # normalize() then constant-folds (2+1)+1 down to 4.
        assert str(store.normalize(result)) == "4"


def test_replace_all_multiple_converges() -> None:
    with AtomStore() as store:
        # f(f(x_)) -> f(x_): collapses nested f() calls to a fixed point.
        pattern = store.parse("f(f(x_))", "pattern_core_py_tests")
        replacement = store.parse("f(x_)", "pattern_core_py_tests")
        target = store.parse("f(f(f(f(a))))", "pattern_core_py_tests")

        result = replace_all_multiple(pattern, replacement, target)
        assert str(result) == "f(a)"


def test_replace_all_multiple_non_convergent_raises() -> None:
    with AtomStore() as store:
        pattern = store.parse("f(x_)", "pattern_core_py_tests")
        replacement = store.parse("f(g(x_))", "pattern_core_py_tests")
        target = store.parse("f(a)", "pattern_core_py_tests")

        with pytest.raises(PatternCoreNonConvergentError):
            replace_all_multiple(pattern, replacement, target, max_iterations=50)


def _only_positive_num(bindings: Dict[str, Atom]) -> bool:
    bound = bindings["pattern_core_py_tests::x_"]
    return bound.tag == "Num" and bound.as_num_float() > 0


def test_replace_all_guarded_rejects_non_matching_bindings() -> None:
    with AtomStore() as store:
        pattern = store.parse("f(x_)", "pattern_core_py_tests")
        replacement = store.parse("g(x_)", "pattern_core_py_tests")
        target = store.parse("f(3) + f(-2)", "pattern_core_py_tests")

        result = replace_all_guarded(pattern, replacement, target, _only_positive_num)
        # Only the f(3) branch satisfies the guard; f(-2) is left untouched -
        # proves the guard is genuinely consulted per-candidate, not just
        # applied once to the whole rule. (normalize()'s canonical Add order
        # puts f(-2) first; see atom_core's ordering contract.)
        assert str(store.normalize(result)) == "f(-2) + g(3)"


def test_replace_all_guarded_none_behaves_like_replace_all() -> None:
    with AtomStore() as store:
        pattern = store.parse("f(x_)", "pattern_core_py_tests")
        replacement = store.parse("x_ + 1", "pattern_core_py_tests")
        target = store.parse("f(f(2))", "pattern_core_py_tests")

        guarded_result = replace_all_guarded(pattern, replacement, target, None)
        plain_result = replace_all(pattern, replacement, target)
        assert str(store.normalize(guarded_result)) == str(store.normalize(plain_result))


def test_replace_all_guarded_always_false_changes_nothing() -> None:
    with AtomStore() as store:
        pattern = store.parse("f(x_)", "pattern_core_py_tests")
        replacement = store.parse("g(x_)", "pattern_core_py_tests")
        target = store.parse("f(3) + f(-2)", "pattern_core_py_tests")

        result = replace_all_guarded(pattern, replacement, target, lambda _bindings: False)
        assert str(result) == str(target)


def test_replace_all_guarded_sees_only_bound_wildcard() -> None:
    seen: Dict[str, Atom] = {}

    def capture(bindings: Dict[str, Atom]) -> bool:
        seen.update(bindings)
        return True

    with AtomStore() as store:
        pattern = store.parse("f(x_)", "pattern_core_py_tests")
        replacement = store.parse("x_", "pattern_core_py_tests")
        target = store.parse("f(5)", "pattern_core_py_tests")

        replace_all_guarded(pattern, replacement, target, capture)
        assert set(seen.keys()) == {"pattern_core_py_tests::x_"}
        assert seen["pattern_core_py_tests::x_"].as_num_float() == 5.0


def test_replace_all_guarded_propagates_guard_exception() -> None:
    def broken(_bindings: Dict[str, Atom]) -> bool:
        raise ValueError("guard exploded")

    with AtomStore() as store:
        pattern = store.parse("f(x_)", "pattern_core_py_tests")
        replacement = store.parse("x_", "pattern_core_py_tests")
        target = store.parse("f(5)", "pattern_core_py_tests")

        with pytest.raises(ValueError, match="guard exploded"):
            replace_all_guarded(pattern, replacement, target, broken)


def test_replace_all_multiple_guarded_converges_with_guard_applied_every_pass() -> None:
    with AtomStore() as store:
        # f(f(x_)) -> f(x_), but only when x_ is still a Num: collapses
        # nested f() calls around a numeric leaf to a fixed point.
        pattern = store.parse("f(f(x_))", "pattern_core_py_tests")
        replacement = store.parse("f(x_)", "pattern_core_py_tests")
        target = store.parse("f(f(f(f(3))))", "pattern_core_py_tests")

        result = replace_all_multiple_guarded(pattern, replacement, target, _only_positive_num)
        assert str(result) == "f(3)"


def test_replace_all_multiple_guarded_non_convergent_raises() -> None:
    with AtomStore() as store:
        pattern = store.parse("f(x_)", "pattern_core_py_tests")
        replacement = store.parse("f(g(x_))", "pattern_core_py_tests")
        target = store.parse("f(a)", "pattern_core_py_tests")

        # An always-true guard is functionally unconditional - this exercises
        # the guarded entry point's non-convergence cap, same scenario as
        # test_replace_all_multiple_non_convergent_raises above.
        with pytest.raises(PatternCoreNonConvergentError):
            replace_all_multiple_guarded(
                pattern, replacement, target, lambda _bindings: True, max_iterations=50
            )
