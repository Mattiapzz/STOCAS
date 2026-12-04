"""M9-T3: cross-extension-module symbol-identity regression test.

Loads two independent shared libraries (ext_a, ext_b) - each dynamically
linking the real `stocas::symbol_table` target - into the same Python
process via ctypes, mirroring the original symbolica.core +
symbolica.community.example split. Asserts a symbol registered via one is
visible/identical via the other: the direct regression test for M2-T5's
decision (see src/symbol_table/CMakeLists.txt's file comment) - if this
test fails, M2-T5 was not actually solved.
"""

import ctypes
import os


def _load(env_var: str) -> ctypes.CDLL:
    return ctypes.CDLL(os.environ[env_var])


_ext_a = _load("CROSS_EXT_A_PATH")
_ext_b = _load("CROSS_EXT_B_PATH")

_ext_a.ext_a_register.argtypes = [ctypes.c_char_p, ctypes.c_char_p]
_ext_a.ext_a_register.restype = ctypes.c_size_t

_ext_b.ext_b_register.argtypes = [ctypes.c_char_p, ctypes.c_char_p]
_ext_b.ext_b_register.restype = ctypes.c_size_t

_ext_b.ext_b_symbol_name.argtypes = [
    ctypes.c_char_p,
    ctypes.c_char_p,
    ctypes.c_char_p,
    ctypes.c_size_t,
]
_ext_b.ext_b_symbol_name.restype = ctypes.c_int


def test_symbol_registered_via_a_is_identical_via_b() -> None:
    id_a = _ext_a.ext_a_register(b"cross_ext", b"shared_probe")
    id_b = _ext_b.ext_b_register(b"cross_ext", b"shared_probe")
    assert id_a == id_b


def test_distinct_names_get_distinct_ids_across_extensions() -> None:
    id_a = _ext_a.ext_a_register(b"cross_ext", b"probe_one")
    id_b = _ext_b.ext_b_register(b"cross_ext", b"probe_two")
    assert id_a != id_b


def test_fully_qualified_symbol_name_round_trips_across_extensions() -> None:
    _ext_a.ext_a_register(b"cross_ext", b"named_probe")
    buffer = ctypes.create_string_buffer(256)
    written = _ext_b.ext_b_symbol_name(b"cross_ext", b"named_probe", buffer, len(buffer))
    assert written > 0
    assert buffer.value.decode("utf-8") == "cross_ext::named_probe"
