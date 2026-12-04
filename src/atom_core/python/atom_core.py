"""Thin ctypes wrapper over atom_core's C API (CLAUDE.md §9)."""

from __future__ import annotations

import ctypes
import os
import sys
from typing import List


def _load_library() -> ctypes.CDLL:
    base = os.path.dirname(os.path.abspath(__file__))
    names = {
        "linux": "libatom_core_c_api.so",
        "darwin": "libatom_core_c_api.dylib",
        "win32": "atom_core_c_api.dll",
    }
    name = names.get(sys.platform, "libatom_core_c_api.so")
    for candidate in (os.path.join(base, name), name):
        try:
            return ctypes.CDLL(candidate)
        except OSError:
            continue
    raise OSError(f"could not locate {name}; build atom_core_c_api first")


_lib = _load_library()


class _CAtom(ctypes.Structure):
    _fields_ = [("store", ctypes.c_void_p), ("index", ctypes.c_uint32)]


_lib.atom_core_atom_store_create.argtypes = [ctypes.POINTER(ctypes.c_void_p)]
_lib.atom_core_atom_store_create.restype = ctypes.c_int

_lib.atom_core_atom_store_free.argtypes = [ctypes.c_void_p]
_lib.atom_core_atom_store_free.restype = None

_lib.atom_core_node_count.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_size_t)]
_lib.atom_core_node_count.restype = ctypes.c_int

_lib.atom_core_num_from_int64.argtypes = [ctypes.c_void_p, ctypes.c_int64, ctypes.POINTER(_CAtom)]
_lib.atom_core_num_from_int64.restype = ctypes.c_int

_lib.atom_core_num_from_fraction.argtypes = [
    ctypes.c_void_p,
    ctypes.c_int64,
    ctypes.c_int64,
    ctypes.POINTER(_CAtom),
]
_lib.atom_core_num_from_fraction.restype = ctypes.c_int

_lib.atom_core_var.argtypes = [
    ctypes.c_void_p,
    ctypes.c_char_p,
    ctypes.c_char_p,
    ctypes.POINTER(_CAtom),
]
_lib.atom_core_var.restype = ctypes.c_int

_lib.atom_core_add.argtypes = [
    ctypes.c_void_p,
    ctypes.POINTER(_CAtom),
    ctypes.c_size_t,
    ctypes.POINTER(_CAtom),
]
_lib.atom_core_add.restype = ctypes.c_int

_lib.atom_core_mul.argtypes = [
    ctypes.c_void_p,
    ctypes.POINTER(_CAtom),
    ctypes.c_size_t,
    ctypes.POINTER(_CAtom),
]
_lib.atom_core_mul.restype = ctypes.c_int

_lib.atom_core_pow.argtypes = [ctypes.c_void_p, _CAtom, _CAtom, ctypes.POINTER(_CAtom)]
_lib.atom_core_pow.restype = ctypes.c_int

_lib.atom_core_fun.argtypes = [
    ctypes.c_void_p,
    ctypes.c_char_p,
    ctypes.c_char_p,
    ctypes.POINTER(_CAtom),
    ctypes.c_size_t,
    ctypes.POINTER(_CAtom),
]
_lib.atom_core_fun.restype = ctypes.c_int

_lib.atom_core_parse.argtypes = [
    ctypes.c_void_p,
    ctypes.c_char_p,
    ctypes.c_char_p,
    ctypes.POINTER(_CAtom),
]
_lib.atom_core_parse.restype = ctypes.c_int

_lib.atom_core_normalize.argtypes = [ctypes.c_void_p, _CAtom, ctypes.POINTER(_CAtom)]
_lib.atom_core_normalize.restype = ctypes.c_int

_lib.atom_core_print.argtypes = [_CAtom, ctypes.c_char_p, ctypes.c_uint, ctypes.POINTER(ctypes.c_uint)]
_lib.atom_core_print.restype = ctypes.c_int

_lib.atom_core_tag.argtypes = [_CAtom, ctypes.POINTER(ctypes.c_int)]
_lib.atom_core_tag.restype = ctypes.c_int

_lib.atom_core_child_count.argtypes = [_CAtom, ctypes.POINTER(ctypes.c_size_t)]
_lib.atom_core_child_count.restype = ctypes.c_int

_lib.atom_core_child.argtypes = [_CAtom, ctypes.c_size_t, ctypes.POINTER(_CAtom)]
_lib.atom_core_child.restype = ctypes.c_int

_lib.atom_core_as_num_string.argtypes = [
    _CAtom,
    ctypes.c_char_p,
    ctypes.c_uint,
    ctypes.POINTER(ctypes.c_uint),
]
_lib.atom_core_as_num_string.restype = ctypes.c_int

_lib.atom_core_as_num_double.argtypes = [_CAtom, ctypes.POINTER(ctypes.c_double)]
_lib.atom_core_as_num_double.restype = ctypes.c_int

_lib.atom_core_as_var_name.argtypes = [
    _CAtom,
    ctypes.c_char_p,
    ctypes.c_uint,
    ctypes.POINTER(ctypes.c_uint),
]
_lib.atom_core_as_var_name.restype = ctypes.c_int

_lib.atom_core_function_head_name.argtypes = [
    _CAtom,
    ctypes.c_char_p,
    ctypes.c_uint,
    ctypes.POINTER(ctypes.c_uint),
]
_lib.atom_core_function_head_name.restype = ctypes.c_int

_lib.atom_core_atoms_equal.argtypes = [_CAtom, _CAtom, ctypes.POINTER(ctypes.c_int)]
_lib.atom_core_atoms_equal.restype = ctypes.c_int


class AtomCoreError(RuntimeError):
    """Base class for all atom_core C API errors."""


class AtomCoreInvalidArgumentError(AtomCoreError):
    """A malformed builder call, or a parse() syntax error."""


class AtomCoreOutOfRangeError(AtomCoreError, IndexError):
    """An out-of-range child/argument index."""


class AtomCoreLogicError(AtomCoreError):
    """An accessor (as_num/as_var/function_head) called on the wrong AtomTag."""


_STATUS_EXCEPTIONS = {
    1: AtomCoreError,
    2: AtomCoreInvalidArgumentError,
    3: AtomCoreOutOfRangeError,
    4: AtomCoreLogicError,
    5: AtomCoreError,
}


def _check(status: int) -> None:
    if status != 0:
        exc_type = _STATUS_EXCEPTIONS.get(status, AtomCoreError)
        raise exc_type(f"atom_core C API call failed with status {status}")


_ATOM_TAG_NAMES = ("Num", "Var", "Add", "Mul", "Pow", "Fun")
_BUFFER_SIZE = 4096


class Atom:
    """A reference to a node interned in some AtomStore's arena.

    Holds a reference to the owning `AtomStore` Python wrapper so the
    underlying C arena can't be garbage-collected while this Atom is still
    reachable - a safety net the raw C API doesn't provide on its own
    (there, using an atom after its store is freed is undefined behavior).
    """

    def __init__(self, store: "AtomStore", c_atom: _CAtom) -> None:
        self._store = store
        self._c_atom = c_atom

    @property
    def tag(self) -> str:
        out_tag = ctypes.c_int()
        _check(_lib.atom_core_tag(self._c_atom, ctypes.byref(out_tag)))
        return _ATOM_TAG_NAMES[out_tag.value]

    def __len__(self) -> int:
        out_count = ctypes.c_size_t()
        _check(_lib.atom_core_child_count(self._c_atom, ctypes.byref(out_count)))
        return out_count.value

    def child(self, index: int) -> "Atom":
        out_child = _CAtom()
        _check(_lib.atom_core_child(self._c_atom, index, ctypes.byref(out_child)))
        return Atom(self._store, out_child)

    def as_num_str(self) -> str:
        buffer = ctypes.create_string_buffer(_BUFFER_SIZE)
        written = ctypes.c_uint()
        _check(_lib.atom_core_as_num_string(self._c_atom, buffer, _BUFFER_SIZE, ctypes.byref(written)))
        return buffer.raw[: written.value].decode("utf-8")

    def as_num_float(self) -> float:
        out_value = ctypes.c_double()
        _check(_lib.atom_core_as_num_double(self._c_atom, ctypes.byref(out_value)))
        return out_value.value

    def as_var_name(self) -> str:
        buffer = ctypes.create_string_buffer(_BUFFER_SIZE)
        written = ctypes.c_uint()
        _check(_lib.atom_core_as_var_name(self._c_atom, buffer, _BUFFER_SIZE, ctypes.byref(written)))
        return buffer.raw[: written.value].decode("utf-8")

    def function_head_name(self) -> str:
        buffer = ctypes.create_string_buffer(_BUFFER_SIZE)
        written = ctypes.c_uint()
        _check(
            _lib.atom_core_function_head_name(self._c_atom, buffer, _BUFFER_SIZE, ctypes.byref(written))
        )
        return buffer.raw[: written.value].decode("utf-8")

    def __str__(self) -> str:
        buffer = ctypes.create_string_buffer(_BUFFER_SIZE)
        written = ctypes.c_uint()
        _check(_lib.atom_core_print(self._c_atom, buffer, _BUFFER_SIZE, ctypes.byref(written)))
        return buffer.raw[: written.value].decode("utf-8")

    def __repr__(self) -> str:
        return f"Atom({self})"

    def __eq__(self, other: object) -> bool:
        if not isinstance(other, Atom):
            return NotImplemented
        out_equal = ctypes.c_int()
        _check(_lib.atom_core_atoms_equal(self._c_atom, other._c_atom, ctypes.byref(out_equal)))
        return bool(out_equal.value)

    def __hash__(self) -> int:
        # No O(1) structural hash is exposed at this binding layer (the C
        # API doesn't wrap AtomView::structural_hash() - a documented scope
        # limit, see atom_core_c_api.hh) - fall back to the canonical
        # string form, consistent with __eq__.
        return hash(str(self))


class AtomStore:
    """Python wrapper around an atom_core::AtomStore arena."""

    def __init__(self) -> None:
        handle = ctypes.c_void_p()
        _check(_lib.atom_core_atom_store_create(ctypes.byref(handle)))
        self._handle = handle

    def __len__(self) -> int:
        out_count = ctypes.c_size_t()
        _check(_lib.atom_core_node_count(self._handle, ctypes.byref(out_count)))
        return out_count.value

    def num(self, value: int) -> Atom:
        out_atom = _CAtom()
        _check(_lib.atom_core_num_from_int64(self._handle, value, ctypes.byref(out_atom)))
        return Atom(self, out_atom)

    def fraction(self, numerator: int, denominator: int) -> Atom:
        out_atom = _CAtom()
        _check(
            _lib.atom_core_num_from_fraction(
                self._handle, numerator, denominator, ctypes.byref(out_atom)
            )
        )
        return Atom(self, out_atom)

    def var(self, namespace_name: str, name: str) -> Atom:
        out_atom = _CAtom()
        _check(
            _lib.atom_core_var(
                self._handle,
                namespace_name.encode("utf-8"),
                name.encode("utf-8"),
                ctypes.byref(out_atom),
            )
        )
        return Atom(self, out_atom)

    def add(self, terms: List[Atom]) -> Atom:
        return self._variadic(_lib.atom_core_add, terms)

    def mul(self, factors: List[Atom]) -> Atom:
        return self._variadic(_lib.atom_core_mul, factors)

    def _variadic(self, fn, atoms: List[Atom]) -> Atom:
        array_type = _CAtom * len(atoms)
        c_atoms = array_type(*(a._c_atom for a in atoms))
        out_atom = _CAtom()
        _check(fn(self._handle, c_atoms, len(atoms), ctypes.byref(out_atom)))
        return Atom(self, out_atom)

    def pow(self, base: Atom, exponent: Atom) -> Atom:
        out_atom = _CAtom()
        _check(
            _lib.atom_core_pow(self._handle, base._c_atom, exponent._c_atom, ctypes.byref(out_atom))
        )
        return Atom(self, out_atom)

    def fun(self, namespace_name: str, head_name: str, args: List[Atom]) -> Atom:
        array_type = _CAtom * len(args)
        c_args = array_type(*(a._c_atom for a in args))
        out_atom = _CAtom()
        _check(
            _lib.atom_core_fun(
                self._handle,
                namespace_name.encode("utf-8"),
                head_name.encode("utf-8"),
                c_args,
                len(args),
                ctypes.byref(out_atom),
            )
        )
        return Atom(self, out_atom)

    def parse(self, expression: str, namespace_name: str) -> Atom:
        out_atom = _CAtom()
        _check(
            _lib.atom_core_parse(
                self._handle,
                expression.encode("utf-8"),
                namespace_name.encode("utf-8"),
                ctypes.byref(out_atom),
            )
        )
        return Atom(self, out_atom)

    def normalize(self, atom: Atom) -> Atom:
        out_atom = _CAtom()
        _check(_lib.atom_core_normalize(self._handle, atom._c_atom, ctypes.byref(out_atom)))
        return Atom(self, out_atom)

    def close(self) -> None:
        if self._handle:
            _lib.atom_core_atom_store_free(self._handle)
            self._handle = ctypes.c_void_p()

    def __enter__(self) -> "AtomStore":
        return self

    def __exit__(self, *_exc_info: object) -> None:
        self.close()

    def __del__(self) -> None:
        self.close()
