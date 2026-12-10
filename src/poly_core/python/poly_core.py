"""Thin ctypes wrapper over poly_core's C API (CLAUDE.md §9).

Operates on `atom_core.Atom` objects directly (same convention as
calculus_core.py/pattern_core.py). Every function here converts to/from
`RationalPolynomial` internally and returns a plain `Atom` - no second
polynomial handle type is exposed (see poly_core_c_api.hh's file comment).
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
        "linux": "libpoly_core_c_api.so",
        "darwin": "libpoly_core_c_api.dylib",
        "win32": "poly_core_c_api.dll",
    }
    name = names.get(sys.platform, "libpoly_core_c_api.so")
    for candidate in (os.path.join(base, name), name):
        try:
            return ctypes.CDLL(candidate)
        except OSError:
            continue
    raise OSError(f"could not locate {name}; build poly_core_c_api first")


_lib = _load_library()

_VARIABLES_ARGTYPES = [ctypes.c_char_p, ctypes.POINTER(ctypes.c_char_p), ctypes.c_size_t]

_lib.poly_core_simplify_rational.argtypes = [_CAtom, *_VARIABLES_ARGTYPES, ctypes.POINTER(_CAtom)]
_lib.poly_core_simplify_rational.restype = ctypes.c_int

for _name in ("add", "sub", "mul", "div"):
    _fn = getattr(_lib, f"poly_core_rational_{_name}")
    _fn.argtypes = [_CAtom, _CAtom, *_VARIABLES_ARGTYPES, ctypes.POINTER(_CAtom)]
    _fn.restype = ctypes.c_int

_lib.poly_core_gcd.argtypes = [_CAtom, _CAtom, *_VARIABLES_ARGTYPES, ctypes.POINTER(_CAtom)]
_lib.poly_core_gcd.restype = ctypes.c_int


class PolyCoreError(RuntimeError):
    """Base class for all poly_core C API errors."""


class PolyCoreInvalidArgumentError(PolyCoreError):
    """A Fun node, an unlisted variable, a non-integer Pow exponent,
    operands from different AtomStores, or (gcd() only) an input with a
    nontrivial denominator as a rational function."""


class PolyCoreDomainError(PolyCoreError):
    """Division by the zero polynomial, or a negative exponent of a zero base."""


_STATUS_EXCEPTIONS = {
    1: PolyCoreError,
    2: PolyCoreInvalidArgumentError,
    3: PolyCoreDomainError,
    4: PolyCoreError,
}


def _check(status: int) -> None:
    if status != 0:
        exc_type = _STATUS_EXCEPTIONS.get(status, PolyCoreError)
        raise exc_type(f"poly_core C API call failed with status {status}")


def _variable_args(variables_namespace: str, variable_names: List[str]):
    names_array = (ctypes.c_char_p * len(variable_names))(
        *(name.encode("utf-8") for name in variable_names)
    )
    return variables_namespace.encode("utf-8"), names_array, len(variable_names)


def simplify_rational(expr: Atom, variables_namespace: str, variable_names: List[str]) -> Atom:
    """Converts `expr` to a RationalPolynomial and back - combines fractions
    and cancels common factors via GCD."""
    out_atom = _CAtom()
    ns, names_array, count = _variable_args(variables_namespace, variable_names)
    _check(
        _lib.poly_core_simplify_rational(expr._c_atom, ns, names_array, count, ctypes.byref(out_atom))
    )
    return Atom(expr._store, out_atom)


def _binary_op(fn, lhs: Atom, rhs: Atom, variables_namespace: str, variable_names: List[str]) -> Atom:
    out_atom = _CAtom()
    ns, names_array, count = _variable_args(variables_namespace, variable_names)
    _check(fn(lhs._c_atom, rhs._c_atom, ns, names_array, count, ctypes.byref(out_atom)))
    return Atom(lhs._store, out_atom)


def rational_add(lhs: Atom, rhs: Atom, variables_namespace: str, variable_names: List[str]) -> Atom:
    """`lhs + rhs`, as rational polynomials over `variable_names`."""
    return _binary_op(_lib.poly_core_rational_add, lhs, rhs, variables_namespace, variable_names)


def rational_sub(lhs: Atom, rhs: Atom, variables_namespace: str, variable_names: List[str]) -> Atom:
    """`lhs - rhs`, as rational polynomials over `variable_names`."""
    return _binary_op(_lib.poly_core_rational_sub, lhs, rhs, variables_namespace, variable_names)


def rational_mul(lhs: Atom, rhs: Atom, variables_namespace: str, variable_names: List[str]) -> Atom:
    """`lhs * rhs`, as rational polynomials over `variable_names`."""
    return _binary_op(_lib.poly_core_rational_mul, lhs, rhs, variables_namespace, variable_names)


def rational_div(lhs: Atom, rhs: Atom, variables_namespace: str, variable_names: List[str]) -> Atom:
    """`lhs / rhs`, as rational polynomials over `variable_names`."""
    return _binary_op(_lib.poly_core_rational_div, lhs, rhs, variables_namespace, variable_names)


def gcd(lhs: Atom, rhs: Atom, variables_namespace: str, variable_names: List[str]) -> Atom:
    """The GCD of `lhs` and `rhs` as plain polynomials (not rational
    functions) over `variable_names`, monic-normalized.

    Raises `PolyCoreInvalidArgumentError` if either input has a nontrivial
    denominator as a rational function (this only accepts plain
    polynomials).
    """
    return _binary_op(_lib.poly_core_gcd, lhs, rhs, variables_namespace, variable_names)
