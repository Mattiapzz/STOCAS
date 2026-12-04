import gc

import pytest
from atom_core import (
    AtomCoreError,
    AtomCoreInvalidArgumentError,
    AtomCoreLogicError,
    AtomCoreOutOfRangeError,
    AtomStore,
)


def test_num_and_var_construction() -> None:
    with AtomStore() as store:
        n = store.num(3)
        assert n.tag == "Num"
        assert n.as_num_str() == "3"
        assert n.as_num_float() == pytest.approx(3.0)

        x = store.var("atom_core_py_tests", "x")
        assert x.tag == "Var"
        assert x.as_var_name() == "atom_core_py_tests::x"


def test_fraction_is_auto_reduced() -> None:
    with AtomStore() as store:
        half = store.fraction(2, 4)
        assert half.as_num_str() == "1/2"


def test_add_mul_pow_fun_and_structural_equality() -> None:
    with AtomStore() as store:
        x = store.var("atom_core_py_tests", "x2")
        one = store.num(1)
        two = store.num(2)

        squared = store.pow(x, two)
        expr_a = store.add([squared, store.mul([two, x]), one])  # x^2 + 2x + 1
        expr_b = store.add([one, store.mul([x, two]), squared])  # same, different order

        assert expr_a == expr_b
        assert expr_a.tag == "Add"
        assert len(expr_a) == 3

        call = store.fun("atom_core_py_tests", "f", [x])
        assert call.tag == "Fun"
        assert call.function_head_name() == "atom_core_py_tests::f"
        assert call.child(0) == x


def test_parse_print_normalize_roundtrip() -> None:
    with AtomStore() as store:
        parsed = store.parse("x3 + x3", "atom_core_py_tests")
        normalized = store.normalize(parsed)
        assert str(normalized) == "2 * x3"

        reparsed = store.parse(str(normalized), "atom_core_py_tests")
        assert reparsed == normalized


def test_atom_keeps_its_store_alive() -> None:
    # Build an atom, drop the only direct reference to its AtomStore, force
    # a GC pass, and confirm the atom is still usable - the Atom wrapper's
    # own reference to the store must keep it alive.
    store = AtomStore()
    atom = store.var("atom_core_py_tests", "x4")
    del store
    gc.collect()
    assert atom.as_var_name() == "atom_core_py_tests::x4"


def test_store_close_is_idempotent() -> None:
    store = AtomStore()
    store.num(1)
    store.close()
    store.close()  # double-close must be a no-op, not a crash


def test_many_create_free_cycles_do_not_leak_handles() -> None:
    # Not a true memory-leak detector (that needs valgrind/ASan on the C++
    # side, already covered by atom_core's own sanitizer-clean test suite)
    # - this exercises the create/free cycle many times, the classic
    # C-API-binding bug class (double-free, use-after-free) a leak test
    # is meant to catch at this layer.
    for _ in range(2000):
        with AtomStore() as store:
            store.add([store.num(1), store.var("atom_core_py_tests", "x5")])


def test_exception_boundary_invalid_argument() -> None:
    # Forces a parse() syntax error (std::invalid_argument on the C++ side).
    with AtomStore() as store:
        with pytest.raises(AtomCoreInvalidArgumentError):
            store.parse("x6 +", "atom_core_py_tests")  # trailing operator, no right operand
        assert issubclass(AtomCoreInvalidArgumentError, AtomCoreError)


def test_exception_boundary_out_of_range() -> None:
    # Forces AtomView::child()'s bounds check (std::out_of_range).
    with AtomStore() as store:
        leaf = store.num(1)
        assert len(leaf) == 0
        with pytest.raises(AtomCoreOutOfRangeError):
            leaf.child(0)
        assert issubclass(AtomCoreOutOfRangeError, AtomCoreError)
        assert issubclass(AtomCoreOutOfRangeError, IndexError)


def test_exception_boundary_logic_error() -> None:
    # Forces AtomView::as_num()'s tag check (std::logic_error) - a Var
    # atom has no numeric value.
    with AtomStore() as store:
        x = store.var("atom_core_py_tests", "x7")
        with pytest.raises(AtomCoreLogicError):
            x.as_num_str()
        with pytest.raises(AtomCoreLogicError):
            x.function_head_name()  # also not a Fun
        assert issubclass(AtomCoreLogicError, AtomCoreError)


def test_exception_boundary_never_a_bare_runtime_error_leak() -> None:
    # Every documented exception type above maps to a *specific* subclass
    # of AtomCoreError, never the bare base class - this is the actual
    # regression test for "the status -> exception mapping stays precise."
    with AtomStore() as store:
        leaf = store.num(1)
        try:
            leaf.child(0)
        except AtomCoreError as exc:
            assert type(exc) is AtomCoreOutOfRangeError
