"""Thin ctypes wrapper over pattern_core's C API (CLAUDE.md §9).

Operates on `atom_core.Atom` objects directly (same convention as
calculus_core.py). `match()`'s substitution map and `Rule.guard` aren't
exposed - a documented scope limit (see pattern_core_c_api.hh).
"""

from __future__ import annotations

import ctypes
import os
import sys

from atom_core import Atom, _CAtom  # noqa: PLC2701 - intentional: shared ABI struct


def _load_library() -> ctypes.CDLL:
    base = os.path.dirname(os.path.abspath(__file__))
    names = {
        "linux": "libpattern_core_c_api.so",
        "darwin": "libpattern_core_c_api.dylib",
        "win32": "pattern_core_c_api.dll",
    }
    name = names.get(sys.platform, "libpattern_core_c_api.so")
    for candidate in (os.path.join(base, name), name):
        try:
            return ctypes.CDLL(candidate)
        except OSError:
            continue
    raise OSError(f"could not locate {name}; build pattern_core_c_api first")


_lib = _load_library()

_lib.pattern_core_wildcard_kind.argtypes = [
    ctypes.c_char_p,
    ctypes.c_char_p,
    ctypes.POINTER(ctypes.c_int),
    ctypes.POINTER(ctypes.c_int),
]
_lib.pattern_core_wildcard_kind.restype = ctypes.c_int

_lib.pattern_core_match.argtypes = [_CAtom, _CAtom, ctypes.POINTER(ctypes.c_int)]
_lib.pattern_core_match.restype = ctypes.c_int

_lib.pattern_core_replace_all.argtypes = [_CAtom, _CAtom, _CAtom, ctypes.POINTER(_CAtom)]
_lib.pattern_core_replace_all.restype = ctypes.c_int

_lib.pattern_core_replace_all_multiple.argtypes = [
    _CAtom,
    _CAtom,
    _CAtom,
    ctypes.c_size_t,
    ctypes.POINTER(_CAtom),
]
_lib.pattern_core_replace_all_multiple.restype = ctypes.c_int


class PatternCoreError(RuntimeError):
    """Base class for all pattern_core C API errors."""


class PatternCoreInvalidArgumentError(PatternCoreError):
    """A pattern misusing a sequence wildcard."""


class PatternCoreNonConvergentError(PatternCoreError):
    """A rule set that never reached a fixed point within the iteration cap."""


_STATUS_EXCEPTIONS = {
    1: PatternCoreError,
    2: PatternCoreInvalidArgumentError,
    3: PatternCoreNonConvergentError,
    4: PatternCoreError,
}

_WILDCARD_KIND_NAMES = ("Single", "AtLeastOne", "AnyCount")


def _check(status: int) -> None:
    if status != 0:
        exc_type = _STATUS_EXCEPTIONS.get(status, PatternCoreError)
        raise exc_type(f"pattern_core C API call failed with status {status}")


def wildcard_kind(namespace_name: str, name: str) -> "str | None":
    """Classifies the symbol `namespace_name::name` as a wildcard, or not.

    Returns one of "Single", "AtLeastOne", "AnyCount", or None.
    """
    out_is_wildcard = ctypes.c_int()
    out_kind = ctypes.c_int()
    _check(
        _lib.pattern_core_wildcard_kind(
            namespace_name.encode("utf-8"),
            name.encode("utf-8"),
            ctypes.byref(out_is_wildcard),
            ctypes.byref(out_kind),
        )
    )
    if not out_is_wildcard.value:
        return None
    return _WILDCARD_KIND_NAMES[out_kind.value]


def match(pattern: Atom, target: Atom) -> bool:
    """Checks whether `pattern` structurally matches `target`."""
    out_matched = ctypes.c_int()
    _check(_lib.pattern_core_match(pattern._c_atom, target._c_atom, ctypes.byref(out_matched)))
    return bool(out_matched.value)


def replace_all(pattern: Atom, replacement: Atom, target: Atom) -> Atom:
    """A single bottom-up `pattern -> replacement` rewrite pass over `target`."""
    out_atom = _CAtom()
    _check(
        _lib.pattern_core_replace_all(
            pattern._c_atom, replacement._c_atom, target._c_atom, ctypes.byref(out_atom)
        )
    )
    return Atom(target._store, out_atom)


def replace_all_multiple(
    pattern: Atom, replacement: Atom, target: Atom, max_iterations: int = 1000
) -> Atom:
    """Repeats `replace_all()` until a fixed point or `max_iterations` passes."""
    out_atom = _CAtom()
    _check(
        _lib.pattern_core_replace_all_multiple(
            pattern._c_atom,
            replacement._c_atom,
            target._c_atom,
            max_iterations,
            ctypes.byref(out_atom),
        )
    )
    return Atom(target._store, out_atom)
