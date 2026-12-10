"""Thin ctypes wrapper over calculus_core's C API (CLAUDE.md §9).

Operates on `atom_core.Atom` objects directly (not a second atom type) -
every atom calculus_core differentiates/expands came from an atom_core
store already. Requires `atom_core` to be importable (see
CMakeLists.txt's PYTHONPATH wiring for the test suite).
"""

from __future__ import annotations

import ctypes
import os
import sys
from typing import List

from atom_core import Atom, _CAtom  # noqa: PLC2701 - intentional: shared ABI struct


def _load_library() -> ctypes.CDLL:
    base = os.path.dirname(os.path.abspath(__file__))
    names = {
        "linux": "libcalculus_core_c_api.so",
        "darwin": "libcalculus_core_c_api.dylib",
        "win32": "calculus_core_c_api.dll",
    }
    name = names.get(sys.platform, "libcalculus_core_c_api.so")
    for candidate in (os.path.join(base, name), name):
        try:
            return ctypes.CDLL(candidate)
        except OSError:
            continue
    raise OSError(f"could not locate {name}; build calculus_core_c_api first")


_lib = _load_library()

_lib.calculus_core_max_series_order.argtypes = []
_lib.calculus_core_max_series_order.restype = ctypes.c_uint

_lib.calculus_core_derivative.argtypes = [
    _CAtom,
    ctypes.c_char_p,
    ctypes.c_char_p,
    ctypes.POINTER(_CAtom),
]
_lib.calculus_core_derivative.restype = ctypes.c_int

_lib.calculus_core_taylor_series.argtypes = [
    _CAtom,
    ctypes.c_char_p,
    ctypes.c_char_p,
    ctypes.c_double,
    ctypes.c_uint,
    ctypes.POINTER(ctypes.c_double),
]
_lib.calculus_core_taylor_series.restype = ctypes.c_int


class CalculusCoreError(RuntimeError):
    """Base class for all calculus_core C API errors."""


class CalculusCoreInvalidArgumentError(CalculusCoreError):
    """A missing derivative hook, a free variable other than the expansion
    variable, a non-unary/unsupported Fun call, or an out-of-range series
    order."""


class CalculusCoreDomainError(CalculusCoreError):
    """A pole or non-positive log argument hit while expanding a series."""


_STATUS_EXCEPTIONS = {
    1: CalculusCoreError,
    2: CalculusCoreInvalidArgumentError,
    3: CalculusCoreDomainError,
    4: CalculusCoreError,
}


def _check(status: int) -> None:
    if status != 0:
        exc_type = _STATUS_EXCEPTIONS.get(status, CalculusCoreError)
        raise exc_type(f"calculus_core C API call failed with status {status}")


def max_series_order() -> int:
    """The maximum order `taylor_series()` can expand to."""
    return int(_lib.calculus_core_max_series_order())


def derivative(expr: Atom, variable_namespace: str, variable_name: str) -> Atom:
    """Differentiates `expr` with respect to `variable_namespace::variable_name`."""
    out_atom = _CAtom()
    _check(
        _lib.calculus_core_derivative(
            expr._c_atom,
            variable_namespace.encode("utf-8"),
            variable_name.encode("utf-8"),
            ctypes.byref(out_atom),
        )
    )
    return Atom(expr._store, out_atom)


def taylor_series(
    expr: Atom, variable_namespace: str, variable_name: str, point: float, order: int
) -> List[float]:
    """Expands `expr` in a Taylor series around `variable == point`, through `order`.

    Returns `order + 1` coefficients, of `(x - point)^0` through `(x -
    point)^order`.
    """
    coefficients = (ctypes.c_double * (order + 1))()
    _check(
        _lib.calculus_core_taylor_series(
            expr._c_atom,
            variable_namespace.encode("utf-8"),
            variable_name.encode("utf-8"),
            point,
            order,
            coefficients,
        )
    )
    return list(coefficients)
