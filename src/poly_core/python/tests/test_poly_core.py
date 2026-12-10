import pytest
from atom_core import AtomStore
from poly_core import (
    PolyCoreDomainError,
    PolyCoreInvalidArgumentError,
    gcd,
    rational_add,
    rational_div,
    rational_mul,
    simplify_rational,
)


def test_simplify_rational_combines_fractions() -> None:
    with AtomStore() as store:
        # (x^2 - 1) / (x - 1) should reduce to x + 1.
        expr = store.parse("(x^2 - 1) / (x - 1)", "poly_core_py_tests")
        result = simplify_rational(expr, "poly_core_py_tests", ["x"])
        assert str(result) == "1 + x"


def test_simplify_rational_is_identity_on_already_reduced_input() -> None:
    with AtomStore() as store:
        expr = store.parse("x + y", "poly_core_py_tests")
        result = simplify_rational(expr, "poly_core_py_tests", ["x", "y"])
        assert str(result) == "x + y"


def test_rational_add_and_mul() -> None:
    with AtomStore() as store:
        lhs = store.parse("1/x", "poly_core_py_tests2")
        rhs = store.parse("1/x", "poly_core_py_tests2")

        summed = rational_add(lhs, rhs, "poly_core_py_tests2", ["x"])
        assert str(summed) == "2 * x^-1"

        product = rational_mul(lhs, rhs, "poly_core_py_tests2", ["x"])
        # Numerator 1 * denominator (x^2)^-1 - RationalPolynomial only
        # guarantees numerator/denominator coprimality and a monic
        # denominator, not collapsing (x^2)^-1 into x^-2.
        assert str(product) == "1 * (x^2)^-1"


def test_rational_div_by_zero_raises_domain_error() -> None:
    with AtomStore() as store:
        lhs = store.num(1)
        rhs = store.num(0)
        with pytest.raises(PolyCoreDomainError):
            rational_div(lhs, rhs, "poly_core_py_tests3", [])


def test_function_call_rejected() -> None:
    with AtomStore() as store:
        expr = store.parse("sin(x)", "poly_core_py_tests4")
        with pytest.raises(PolyCoreInvalidArgumentError):
            simplify_rational(expr, "poly_core_py_tests4", ["x"])


def test_gcd_of_two_polynomials_with_a_shared_factor() -> None:
    with AtomStore() as store:
        # (x+1)*(x+2) and (x+1)*(x+3) share the factor (x+1).
        lhs = store.parse("(x + 1) * (x + 2)", "poly_core_py_tests5")
        rhs = store.parse("(x + 1) * (x + 3)", "poly_core_py_tests5")
        result = gcd(lhs, rhs, "poly_core_py_tests5", ["x"])
        assert str(result) == "1 + x"


def test_gcd_rejects_a_rational_function_input() -> None:
    with AtomStore() as store:
        lhs = store.parse("1/x", "poly_core_py_tests6")
        rhs = store.parse("x", "poly_core_py_tests6")
        with pytest.raises(PolyCoreInvalidArgumentError):
            gcd(lhs, rhs, "poly_core_py_tests6", ["x"])
