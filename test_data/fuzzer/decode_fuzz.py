import dataclasses
import typing

import ssrjson

_SENTINEL = object()


class _SubStr(str):
    pass


@dataclasses.dataclass
class _Node:
    # every field is optional, so any object whose keys happen to match decodes
    a: typing.Any = None
    b: "list[_Node] | None" = None
    s: str | None = None
    n: float | None = None
    t: tuple[int, ...] = ()

    def __post_init__(self):
        # nested loads() calls from inside a callback of the outer decode
        if isinstance(self.s, str) and self.s[:1] in ("[", "{"):
            _loads_variants(self.s)


_TYPES = (
    list[typing.Any],
    dict[str, typing.Any],
    _Node,
    list[_Node],
    dict[str, _Node | None],
    tuple[int, ...],
    list[str | None],
    list[float],
)


def _loads_variants(inp):
    for tp in _TYPES:
        try:
            ssrjson.loads(inp, type=tp)
        except Exception:
            pass


def fuzz_bytes_input(input_bytes: bytes):
    try:
        decoded = ssrjson.loads(input_bytes)
    except Exception:
        decoded = _SENTINEL
    if decoded is not _SENTINEL:
        ssrjson.dumps(decoded)
        ssrjson.dumps_to_bytes(decoded)
    _loads_variants(input_bytes)
    _loads_variants(bytearray(input_bytes))
    try:
        input_str = input_bytes.decode("utf-8")
    except Exception:
        return
    try:
        decoded = ssrjson.loads(input_str)
    except Exception:
        decoded = _SENTINEL
    if decoded is not _SENTINEL:
        ssrjson.dumps(decoded)
        ssrjson.dumps_to_bytes(decoded)
    _loads_variants(input_str)
    try:
        ssrjson.loads(_SubStr(input_str))
    except Exception:
        pass
