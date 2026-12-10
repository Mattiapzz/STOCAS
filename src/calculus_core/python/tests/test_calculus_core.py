import math

import pytest
from atom_core import AtomStore
from calculus_core import (
    CalculusCoreDomainError,
    CalculusCoreInvalidArgumentError,
    derivative,
    max_series_order,
    taylor_series,
)


def test_derivative_power_rule() -> None:
    with AtomStore() as store:
        expr = store.parse("x^3", "calculus_core_py_tests")
        deriv = derivative(expr, "calculus_core_py_tests", "x")
        normalized = store.normalize(deriv)
        # 3 * x^(3-1) * 1, unsimplified by derivative() but normalize()s to 3*x^2.
        assert str(normalized) == "3 * x^2"


def test_derivative_sin_uses_prebuilt_hook() -> None:
    with AtomStore() as store:
        expr = store.parse("sin(x)", "calculus_core")
        deriv = derivative(expr, "calculus_core", "x")
        normalized = store.normalize(deriv)
        assert str(normalized) == "cos(x)"


def test_derivative_unregistered_function_raises() -> None:
    with AtomStore() as store:
        expr = store.fun("calculus_core_py_tests", "my_unregistered_fn", [store.var("calculus_core_py_tests", "x")])
        with pytest.raises(CalculusCoreInvalidArgumentError):
            derivative(expr, "calculus_core_py_tests", "x")


def test_max_series_order_is_positive() -> None:
    assert max_series_order() >= 4


def test_taylor_series_exp() -> None:
    with AtomStore() as store:
        expr = store.parse("exp(x)", "calculus_core")
        coeffs = taylor_series(expr, "calculus_core", "x", 0.0, 6)
        assert len(coeffs) == 7
        for k, value in enumerate(coeffs):
            assert value == pytest.approx(1.0 / math.factorial(k), abs=1e-9)


def test_taylor_series_sin() -> None:
    with AtomStore() as store:
        expr = store.parse("sin(x)", "calculus_core")
        coeffs = taylor_series(expr, "calculus_core", "x", 0.0, 5)
        # sin(x) = x - x^3/6 + x^5/120 - ...
        assert coeffs[0] == pytest.approx(0.0, abs=1e-9)
        assert coeffs[1] == pytest.approx(1.0, abs=1e-9)
        assert coeffs[2] == pytest.approx(0.0, abs=1e-9)
        assert coeffs[3] == pytest.approx(-1.0 / 6.0, abs=1e-9)
        assert coeffs[5] == pytest.approx(1.0 / 120.0, abs=1e-9)


def test_taylor_series_order_too_large_raises() -> None:
    with AtomStore() as store:
        expr = store.parse("exp(x)", "calculus_core")
        with pytest.raises(CalculusCoreInvalidArgumentError):
            taylor_series(expr, "calculus_core", "x", 0.0, max_series_order() + 1)


def test_taylor_series_pole_raises_domain_error() -> None:
    with AtomStore() as store:
        # 1/x has a pole at x=0.
        expr = store.parse("x^-1", "calculus_core")
        with pytest.raises(CalculusCoreDomainError):
            taylor_series(expr, "calculus_core", "x", 0.0, 3)
