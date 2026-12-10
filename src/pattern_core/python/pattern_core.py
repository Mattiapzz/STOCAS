"""Thin ctypes wrapper over pattern_core's C API (CLAUDE.md §9).

Operates on `atom_core.Atom` objects directly (same convention as
calculus_core.py). `match()`'s raw substitution map still isn't exposed -
a documented scope limit (see pattern_core_c_api.hh) - but `Rule.guard` is,
via `replace_all_guarded()`/`replace_all_multiple_guarded()`: a Python
callable taking a `dict[str, Atom]` of the match's `WildcardKind.Single`
bindings (keyed by fully-qualified `"namespace::name"`) and returning bool.
"""

from __future__ import annotations

import ctypes
import os
import sys
from typing import Callable, Dict, List, Optional

from atom_core import Atom, AtomStore, _CAtom  # noqa: PLC2701 - intentional: shared ABI struct

Guard = Callable[[Dict[str, Atom]], bool]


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

# Mirrors PatternCoreGuardFn (pattern_core_c_api.hh): a plain C callback, not
# bound to any particular Python guard - _make_guard_trampoline() below wraps
# a user Guard into one of these.
_PatternCoreGuardFn = ctypes.CFUNCTYPE(
    ctypes.c_int,
    ctypes.c_void_p,
    ctypes.POINTER(ctypes.c_char_p),
    ctypes.POINTER(_CAtom),
    ctypes.c_size_t,
)

_lib.pattern_core_replace_all_guarded.argtypes = [
    _CAtom,
    _CAtom,
    _CAtom,
    _PatternCoreGuardFn,
    ctypes.c_void_p,
    ctypes.POINTER(_CAtom),
]
_lib.pattern_core_replace_all_guarded.restype = ctypes.c_int

_lib.pattern_core_replace_all_multiple_guarded.argtypes = [
    _CAtom,
    _CAtom,
    _CAtom,
    _PatternCoreGuardFn,
    ctypes.c_void_p,
    ctypes.c_size_t,
    ctypes.POINTER(_CAtom),
]
_lib.pattern_core_replace_all_multiple_guarded.restype = ctypes.c_int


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


def _make_guard_trampoline(store: AtomStore, guard: Guard):
    """Wraps a Python `Guard` into a `_PatternCoreGuardFn` ctypes callback
    pattern_core_c_api.cc can call back into during matching.

    ctypes silently swallows (prints to stderr, returns a default value)
    any Python exception that escapes a CFUNCTYPE callback, rather than
    letting it unwind across the C++ call stack above it (which would be
    undefined behavior) - but that default return would read as "reject
    the match", hiding real bugs inside `guard`. This instead captures the
    exception in `errors` and the caller re-raises it once the outer C API
    call returns, so a buggy guard still surfaces as a Python exception
    instead of a silently-wrong rewrite.

    Returns `(trampoline, errors)`; `trampoline` must be kept alive (by the
    caller holding a reference) for the duration of the C API call it's
    passed to - ctypes does not keep a CFUNCTYPE instance alive on its own.
    """
    errors: List[BaseException] = []

    def trampoline(
        _user_data: int,
        names: "ctypes.Array[ctypes.c_char_p]",
        atoms: "ctypes.Array[_CAtom]",
        count: int,
    ) -> int:
        try:
            bindings = {}
            for i in range(count):
                # atoms[i] is a *view* into the C side's (ephemeral,
                # call-scoped) array, not an independent copy - ctypes
                # indexes a POINTER(Structure) by reference into the
                # original buffer. Copying the fields out into a fresh
                # _CAtom here is required: `bindings` (and any Atom built
                # from it) may be retained by `guard` past this call, by
                # which point the C side's array is gone.
                copied = _CAtom(store=atoms[i].store, index=atoms[i].index)
                bindings[names[i].decode("utf-8")] = Atom(store, copied)
            return 1 if guard(bindings) else 0
        except BaseException as exc:  # noqa: BLE001 - must not escape the C boundary
            errors.append(exc)
            return 0

    return _PatternCoreGuardFn(trampoline), errors


def replace_all_guarded(
    pattern: Atom, replacement: Atom, target: Atom, guard: Optional[Guard]
) -> Atom:
    """Same as `replace_all()`, but a match is only accepted if `guard`
    returns true for its `WildcardKind.Single` bindings (a `dict[str,
    Atom]` keyed by fully-qualified `"namespace::name"`; sequence-wildcard
    bindings aren't representable here and are omitted). `guard=None`
    accepts every structural match, same as plain `replace_all()`."""
    out_atom = _CAtom()
    c_guard, errors = _make_guard_trampoline(target._store, guard) if guard is not None else (
        _PatternCoreGuardFn(),
        [],
    )
    _check(
        _lib.pattern_core_replace_all_guarded(
            pattern._c_atom,
            replacement._c_atom,
            target._c_atom,
            c_guard,
            None,
            ctypes.byref(out_atom),
        )
    )
    if errors:
        raise errors[0]
    return Atom(target._store, out_atom)


def replace_all_multiple_guarded(
    pattern: Atom,
    replacement: Atom,
    target: Atom,
    guard: Optional[Guard],
    max_iterations: int = 1000,
) -> Atom:
    """Same as `replace_all_multiple()`, but every pass's matches are
    filtered through `guard` (see `replace_all_guarded()`)."""
    out_atom = _CAtom()
    c_guard, errors = _make_guard_trampoline(target._store, guard) if guard is not None else (
        _PatternCoreGuardFn(),
        [],
    )
    _check(
        _lib.pattern_core_replace_all_multiple_guarded(
            pattern._c_atom,
            replacement._c_atom,
            target._c_atom,
            c_guard,
            None,
            max_iterations,
            ctypes.byref(out_atom),
        )
    )
    if errors:
        raise errors[0]
    return Atom(target._store, out_atom)
