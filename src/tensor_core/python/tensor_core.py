"""Thin ctypes wrapper over tensor_core's C API (CLAUDE.md §9).

Unlike calculus_core.py/pattern_core.py/poly_core.py, this module does not
operate on `atom_core.Atom` - `Matrix<R>` is purely numeric, so `Matrix`
here wraps the opaque `TensorCoreMatrix*` handle directly, with no
dependency on atom_core at all.

Entries are *set* as exact `(numerator, denominator)` int pairs but *read
back* as decimal strings (`"n"` or `"n/d"`), since a computed entry (e.g.
from `solve()`) isn't bounded to the range of a machine integer - see
tensor_core_c_api.hh's file comment.
"""

from __future__ import annotations

import ctypes
import os
import sys
from fractions import Fraction
from typing import Tuple


def _load_library() -> ctypes.CDLL:
    base = os.path.dirname(os.path.abspath(__file__))
    names = {
        "linux": "libtensor_core_c_api.so",
        "darwin": "libtensor_core_c_api.dylib",
        "win32": "tensor_core_c_api.dll",
    }
    name = names.get(sys.platform, "libtensor_core_c_api.so")
    for candidate in (os.path.join(base, name), name):
        try:
            return ctypes.CDLL(candidate)
        except OSError:
            continue
    raise OSError(f"could not locate {name}; build tensor_core_c_api first")


_lib = _load_library()

_lib.tensor_core_matrix_create.argtypes = [
    ctypes.c_size_t,
    ctypes.c_size_t,
    ctypes.POINTER(ctypes.c_void_p),
]
_lib.tensor_core_matrix_create.restype = ctypes.c_int

_lib.tensor_core_matrix_free.argtypes = [ctypes.c_void_p]
_lib.tensor_core_matrix_free.restype = None

_lib.tensor_core_matrix_num_rows.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_size_t)]
_lib.tensor_core_matrix_num_rows.restype = ctypes.c_int

_lib.tensor_core_matrix_num_cols.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_size_t)]
_lib.tensor_core_matrix_num_cols.restype = ctypes.c_int

_lib.tensor_core_matrix_set.argtypes = [
    ctypes.c_void_p,
    ctypes.c_size_t,
    ctypes.c_size_t,
    ctypes.c_int64,
    ctypes.c_int64,
]
_lib.tensor_core_matrix_set.restype = ctypes.c_int

_lib.tensor_core_matrix_get.argtypes = [
    ctypes.c_void_p,
    ctypes.c_size_t,
    ctypes.c_size_t,
    ctypes.c_char_p,
    ctypes.c_uint,
    ctypes.POINTER(ctypes.c_uint),
]
_lib.tensor_core_matrix_get.restype = ctypes.c_int

_lib.tensor_core_matrix_rank.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_size_t)]
_lib.tensor_core_matrix_rank.restype = ctypes.c_int

_lib.tensor_core_matrix_solve.argtypes = [
    ctypes.c_void_p,
    ctypes.c_void_p,
    ctypes.POINTER(ctypes.c_void_p),
]
_lib.tensor_core_matrix_solve.restype = ctypes.c_int

_lib.tensor_core_ff_matrix_create.argtypes = [
    ctypes.c_uint64,
    ctypes.c_size_t,
    ctypes.c_size_t,
    ctypes.POINTER(ctypes.c_void_p),
]
_lib.tensor_core_ff_matrix_create.restype = ctypes.c_int

_lib.tensor_core_ff_matrix_free.argtypes = [ctypes.c_void_p]
_lib.tensor_core_ff_matrix_free.restype = None

_lib.tensor_core_ff_matrix_num_rows.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_size_t)]
_lib.tensor_core_ff_matrix_num_rows.restype = ctypes.c_int

_lib.tensor_core_ff_matrix_num_cols.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_size_t)]
_lib.tensor_core_ff_matrix_num_cols.restype = ctypes.c_int

_lib.tensor_core_ff_matrix_set.argtypes = [
    ctypes.c_void_p,
    ctypes.c_size_t,
    ctypes.c_size_t,
    ctypes.c_uint64,
]
_lib.tensor_core_ff_matrix_set.restype = ctypes.c_int

_lib.tensor_core_ff_matrix_get.argtypes = [
    ctypes.c_void_p,
    ctypes.c_size_t,
    ctypes.c_size_t,
    ctypes.POINTER(ctypes.c_uint64),
]
_lib.tensor_core_ff_matrix_get.restype = ctypes.c_int

_lib.tensor_core_ff_matrix_rank.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_size_t)]
_lib.tensor_core_ff_matrix_rank.restype = ctypes.c_int

_lib.tensor_core_ff_matrix_solve.argtypes = [
    ctypes.c_void_p,
    ctypes.c_void_p,
    ctypes.POINTER(ctypes.c_void_p),
]
_lib.tensor_core_ff_matrix_solve.restype = ctypes.c_int

_GET_BUFFER_SIZE = 256


class TensorCoreError(RuntimeError):
    """Base class for all tensor_core C API errors."""


class TensorCoreInvalidArgumentError(TensorCoreError):
    """A shape mismatch, a zero denominator, or (for solve()) a non-square
    coefficient matrix / row-count mismatch."""


class TensorCoreOutOfRangeError(TensorCoreError):
    """A row or column index out of bounds."""


class TensorCoreDomainError(TensorCoreError):
    """solve()'s coefficient matrix is singular, or the system is
    inconsistent."""


_STATUS_EXCEPTIONS = {
    1: TensorCoreError,
    2: TensorCoreInvalidArgumentError,
    3: TensorCoreOutOfRangeError,
    4: TensorCoreDomainError,
    5: TensorCoreError,
}


def _check(status: int) -> None:
    if status != 0:
        exc_type = _STATUS_EXCEPTIONS.get(status, TensorCoreError)
        raise exc_type(f"tensor_core C API call failed with status {status}")


class Matrix:
    """A dense matrix of exact rationals, backed by a `TensorCoreMatrix*`
    handle owned by this object."""

    def __init__(self, rows: int, cols: int, _handle: ctypes.c_void_p | None = None) -> None:
        if _handle is not None:
            self._handle = _handle
            return
        handle = ctypes.c_void_p()
        _check(_lib.tensor_core_matrix_create(rows, cols, ctypes.byref(handle)))
        self._handle = handle

    def __del__(self) -> None:
        handle = getattr(self, "_handle", None)
        if handle is not None:
            _lib.tensor_core_matrix_free(handle)

    @property
    def num_rows(self) -> int:
        out = ctypes.c_size_t()
        _check(_lib.tensor_core_matrix_num_rows(self._handle, ctypes.byref(out)))
        return out.value

    @property
    def num_cols(self) -> int:
        out = ctypes.c_size_t()
        _check(_lib.tensor_core_matrix_num_cols(self._handle, ctypes.byref(out)))
        return out.value

    def set(self, row: int, col: int, value: Tuple[int, int] | int | Fraction) -> None:
        """Sets the entry at (row, col). `value` may be an int, a
        (numerator, denominator) pair, or a `fractions.Fraction`."""
        if isinstance(value, Fraction):
            numerator, denominator = value.numerator, value.denominator
        elif isinstance(value, tuple):
            numerator, denominator = value
        else:
            numerator, denominator = value, 1
        _check(_lib.tensor_core_matrix_set(self._handle, row, col, numerator, denominator))

    def get(self, row: int, col: int) -> Fraction:
        """Returns the entry at (row, col) as an exact `fractions.Fraction`."""
        buffer = ctypes.create_string_buffer(_GET_BUFFER_SIZE)
        written = ctypes.c_uint()
        _check(
            _lib.tensor_core_matrix_get(
                self._handle, row, col, buffer, _GET_BUFFER_SIZE, ctypes.byref(written)
            )
        )
        text = buffer.value.decode("utf-8")
        numerator, _, denominator = text.partition("/")
        return Fraction(int(numerator), int(denominator) if denominator else 1)

    def rank(self) -> int:
        out = ctypes.c_size_t()
        _check(_lib.tensor_core_matrix_rank(self._handle, ctypes.byref(out)))
        return out.value

    def solve(self, rhs: "Matrix") -> "Matrix":
        """Solves `self * x = rhs` for a square coefficient matrix."""
        out_handle = ctypes.c_void_p()
        _check(_lib.tensor_core_matrix_solve(self._handle, rhs._handle, ctypes.byref(out_handle)))
        return Matrix(0, 0, _handle=out_handle)


class FiniteFieldMatrix:
    """A dense matrix over Z/modulus Z (exact modular arithmetic), backed by
    a `TensorCoreFiniteFieldMatrix*` handle owned by this object.

    Unlike `Matrix` (over Q), entries are plain `int` residues - no
    numerator/denominator, nothing to read back as a string, since every
    value is already bounded to `[0, modulus)`.
    """

    def __init__(
        self, modulus: int, rows: int, cols: int, _handle: ctypes.c_void_p | None = None
    ) -> None:
        self.modulus = modulus
        if _handle is not None:
            self._handle = _handle
            return
        handle = ctypes.c_void_p()
        _check(_lib.tensor_core_ff_matrix_create(modulus, rows, cols, ctypes.byref(handle)))
        self._handle = handle

    def __del__(self) -> None:
        handle = getattr(self, "_handle", None)
        if handle is not None:
            _lib.tensor_core_ff_matrix_free(handle)

    @property
    def num_rows(self) -> int:
        out = ctypes.c_size_t()
        _check(_lib.tensor_core_ff_matrix_num_rows(self._handle, ctypes.byref(out)))
        return out.value

    @property
    def num_cols(self) -> int:
        out = ctypes.c_size_t()
        _check(_lib.tensor_core_ff_matrix_num_cols(self._handle, ctypes.byref(out)))
        return out.value

    def set(self, row: int, col: int, value: int) -> None:
        """Sets the entry at (row, col) to `value` mod this matrix's modulus."""
        _check(_lib.tensor_core_ff_matrix_set(self._handle, row, col, value % self.modulus))

    def get(self, row: int, col: int) -> int:
        """Returns the entry at (row, col), already reduced mod this
        matrix's modulus."""
        out = ctypes.c_uint64()
        _check(_lib.tensor_core_ff_matrix_get(self._handle, row, col, ctypes.byref(out)))
        return out.value

    def rank(self) -> int:
        out = ctypes.c_size_t()
        _check(_lib.tensor_core_ff_matrix_rank(self._handle, ctypes.byref(out)))
        return out.value

    def solve(self, rhs: "FiniteFieldMatrix") -> "FiniteFieldMatrix":
        """Solves `self * x = rhs` for a square coefficient matrix.
        `rhs` must share this matrix's modulus."""
        out_handle = ctypes.c_void_p()
        _check(
            _lib.tensor_core_ff_matrix_solve(self._handle, rhs._handle, ctypes.byref(out_handle))
        )
        return FiniteFieldMatrix(self.modulus, 0, 0, _handle=out_handle)
