import pytest
from atom_core import AtomStore
from pattern_core import (
    PatternCoreNonConvergentError,
    match,
    replace_all,
    replace_all_multiple,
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
