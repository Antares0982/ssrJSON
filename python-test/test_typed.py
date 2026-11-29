import dataclasses
import gc
import json
import math
import threading
import typing
import weakref
from dataclasses import InitVar, dataclass, field
from typing import Any, ClassVar, Optional, Union

import pytest
import ssrjson

JSONDecodeError = ssrjson.JSONDecodeError


def loads_all(text, tp):
    """Decode `text` from every input representation and check they agree."""
    results = [
        ssrjson.loads(text, type=tp),
        ssrjson.loads(text.encode(), type=tp),
        ssrjson.loads(bytearray(text.encode()), type=tp),
    ]
    for r in results[1:]:
        assert r == results[0]
        assert type(r) is type(results[0])
    return results[0]


def raises_all(text, tp, match=None):
    """Check that `text` fails to decode as `tp` from both str and bytes."""
    for inp in (text, text.encode()):
        with pytest.raises(JSONDecodeError, match=match):
            ssrjson.loads(inp, type=tp)


def _accepts(fn):
    try:
        fn()
    except JSONDecodeError:
        return False
    return True


@dataclass
class User:
    name: str
    groups: list[str]
    email: str | None = None


@dataclass
class Node:
    value: int
    children: "list[Node]" = field(default_factory=list)


@dataclass
class Left:
    right: "Optional[Right]"
    tag: str = "l"


@dataclass
class Right:
    left: "Left | None"
    tag: str = "r"


@dataclass
class Base:
    a: int
    b: str = "base"


@dataclass
class Derived(Base):
    c: float = 0.0
    b: str = "derived"


@dataclass(slots=True)
class Slotted:
    x: int
    y: list[int] = field(default_factory=list)


@dataclass(frozen=True)
class Frozen:
    x: int
    y: str = "y"


@dataclass(frozen=True, slots=True)
class FrozenSlotted:
    x: int
    y: tuple[int, ...] = ()


@dataclass
class Holder:
    users: dict[str, User]
    pairs: list[tuple[str, int]]
    fixed: tuple[int, str, bool]


class TestInterface:
    def test_example(self):
        data = b'[{"name":"alice","groups":["admin"]}]'
        assert ssrjson.loads(data, type=list[User]) == [User("alice", ["admin"])]
        assert ssrjson.loads("[1,2]", type=tuple[int, ...]) == (1, 2)

    def test_any_is_plain_loads(self):
        text = '{"a": [1, 2.5, "x", null, true, {"b": []}], "big": 123456789012345678901234567890}'
        assert ssrjson.loads(text, type=Any) == ssrjson.loads(text)
        assert ssrjson.loads(text, type=Optional[Any]) == ssrjson.loads(text)

    def test_input_representations(self):
        class SubStr(str):
            pass

        for name in ["ascii", "é", "中文", "\U0001f600"]:
            text = json.dumps(
                [{"name": name, "groups": [name, "x"]}], ensure_ascii=False
            )
            expected = [User(name, [name, "x"])]
            assert loads_all(text, list[User]) == expected
            assert ssrjson.loads(SubStr(text), type=list[User]) == expected
            assert (
                loads_all(json.dumps(json.loads(text), indent=2), list[User])
                == expected
            )
            assert (
                loads_all(json.dumps(json.loads(text), indent="\t"), list[User])
                == expected
            )
            assert loads_all(" \n\t" + text + " \r\n", list[User]) == expected

    def test_escaped_keys_and_values(self):
        assert loads_all('{"n\\u0061me": "\\u00e9\\n", "groups": []}', User) == User(
            "é\n", []
        )

    def test_root_scalars(self):
        assert loads_all("null", None) is None
        assert loads_all("null", type(None)) is None
        assert loads_all("true", bool) is True
        assert loads_all("false", bool) is False
        assert loads_all("-12", int) == -12
        assert loads_all('"s"', str) == "s"
        assert loads_all("1", float) == 1.0
        assert loads_all("null", Optional[int]) is None
        assert loads_all("3", int | None) == 3

    def test_bare_containers(self):
        assert loads_all('[1, "a", {"b": null}]', list) == [1, "a", {"b": None}]
        assert loads_all('{"a": [1]}', dict) == {"a": [1]}
        assert loads_all("[1, [2]]", tuple) == (1, [2])

    def test_typing_aliases(self):
        assert loads_all("[1, null]", typing.List[Optional[int]]) == [1, None]
        assert loads_all('{"a": 1}', typing.Dict[str, int]) == {"a": 1}
        assert loads_all("[1, 2]", typing.Tuple[int, ...]) == (1, 2)
        assert loads_all('[1, "a"]', typing.Tuple[int, str]) == (1, "a")
        assert loads_all("[]", typing.Tuple[()]) == ()
        assert loads_all("[]", tuple[()]) == ()
        assert loads_all("[1]", typing.List) == [1]
        assert loads_all("null", Union[str, None]) is None
        assert loads_all('"x"', typing.Annotated[str, "meta"]) == "x"
        # Annotated keeps the annotated type in __origin__, like List[int] keeps list
        assert loads_all("[[1]]", typing.Annotated[list, "meta"]) == [[1]]
        assert loads_all(
            "[1, null]", list[typing.Annotated[Optional[int], "meta"]]
        ) == [1, None]
        assert loads_all("[null]", list[typing.Optional[typing.List[int]]]) == [None]


class TestScalars:
    def test_int_range(self):
        assert loads_all(str(-(2**63)), int) == -(2**63)
        assert loads_all(str(2**64 - 1), int) == 2**64 - 1
        for text in [str(-(2**63) - 1), str(2**64), "1" * 30]:
            with pytest.raises(JSONDecodeError, match="integer out of range"):
                ssrjson.loads(text, type=int)
        for text in ["1.0", "1e3", "-0.5", "NaN", "Infinity", "-Infinity"]:
            with pytest.raises(JSONDecodeError, match="expected int, got float"):
                ssrjson.loads(text, type=int)
        with pytest.raises(JSONDecodeError, match="expected int, got bool"):
            ssrjson.loads("true", type=int)
        with pytest.raises(JSONDecodeError, match="expected int, got str"):
            ssrjson.loads('"1"', type=int)

    def test_float(self):
        for text in [
            "1",
            "-2",
            str(2**64 - 1),
            str(-(2**63)),
            "1.5",
            "1e400",
            "1" * 400,
        ]:
            r = loads_all(text, float)
            assert type(r) is float
            assert r == float(ssrjson.loads(text))
        assert loads_all("Infinity", float) == float("inf")
        assert loads_all("-Infinity", float) == float("-inf")
        for inp in ["[NaN, nan, -NaN]", b"[NaN, nan, -NaN]"]:
            assert all(math.isnan(x) for x in ssrjson.loads(inp, type=list[float]))
        with pytest.raises(JSONDecodeError, match="expected float, got bool"):
            ssrjson.loads("false", type=float)
        with pytest.raises(JSONDecodeError, match="expected float, got None"):
            ssrjson.loads("null", type=float)

    def test_bool_and_none(self):
        with pytest.raises(JSONDecodeError, match="expected bool, got int"):
            ssrjson.loads("1", type=bool)
        with pytest.raises(JSONDecodeError, match="expected None, got int"):
            ssrjson.loads("0", type=None)
        with pytest.raises(JSONDecodeError, match="expected str, got None"):
            ssrjson.loads("null", type=str)

    def test_syntax_errors(self):
        for text in [
            "[1,]",
            '{"name": "a",}',
            "[1 2]",
            '{"a" 1}',
            "[tru]",
            "[nul]",
            '["a]',
            "[-]",
            "[1] x",
            "",
            "  ",
        ]:
            raises_all(text, list[Any])


class TestDataclass:
    def test_missing_and_null(self):
        assert loads_all('{"name": "a", "groups": []}', User) == User("a", [])
        assert loads_all('{"name": "a", "groups": [], "email": null}', User) == User(
            "a", []
        )

        @dataclass
        class Required:
            email: str | None

        assert loads_all('{"email": null}', Required) == Required(None)
        with pytest.raises(
            JSONDecodeError,
            match=r"missing required field 'email' at \$, at position 1",
        ):
            ssrjson.loads("{}", type=Required)
        with pytest.raises(
            JSONDecodeError, match=r"missing required field 'name' at \$\[1\]"
        ):
            ssrjson.loads(
                '[{"name": "a", "groups": []}, {"groups": []}]', type=list[User]
            )

    def test_unknown_fields_skipped_but_validated(self):
        text = '{"x": {"deep": [1, {"y": [null, "z"]}]}, "name": "a", "groups": [], "w": -1.5e3}'
        assert loads_all(text, User) == User("a", [])
        for bad in [
            '{"x": [1,], "name": "a", "groups": []}',
            '{"x": {"y" 1}, "name": "a", "groups": []}',
            '{"x": tru}',
        ]:
            raises_all(bad, User)

    def test_out_of_order_fields(self):
        u = loads_all('{"email": "e", "groups": ["g"], "name": "n"}', User)
        assert u == User("n", ["g"], "e")
        assert list(vars(u)) == list(vars(User("n", ["g"], "e")))

    def test_duplicate_fields(self):
        assert loads_all('{"name": "a", "name": "b", "groups": []}', User).name == "b"
        with pytest.raises(JSONDecodeError, match=r"expected str, got int at \$\.name"):
            ssrjson.loads('{"name": 1, "name": "b", "groups": []}', type=User)
        with pytest.raises(JSONDecodeError, match=r"expected str, got int at \$\.name"):
            ssrjson.loads('{"name": "a", "name": 1, "groups": []}', type=User)

    def test_default_factory(self):
        a, b = ssrjson.loads('[{"value": 1}, {"value": 2}]', type=list[Node])
        assert a.children == [] and b.children == []
        assert a.children is not b.children

    def test_recursive(self):
        text = '{"value": 1, "children": [{"value": 2, "children": [{"value": 3}]}, {"value": 4}]}'
        assert loads_all(text, Node) == Node(1, [Node(2, [Node(3)]), Node(4)])
        assert loads_all('{"right": {"left": {"right": null}}}', Left) == Left(
            Right(Left(None))
        )
        assert loads_all('{"left": null, "tag": "x"}', Right) == Right(None, "x")

    def test_inheritance(self):
        assert loads_all('{"a": 1}', Derived) == Derived(1, "derived", 0.0)
        assert loads_all('{"a": 1, "b": "x", "c": 2}', Derived) == Derived(1, "x", 2.0)
        assert loads_all('{"a": 1}', Base) == Base(1)

    def test_slots_and_frozen(self):
        assert loads_all('{"x": 1, "y": [2]}', Slotted) == Slotted(1, [2])
        assert loads_all('{"x": 1}', Slotted).y == []
        f = loads_all('{"x": 1}', Frozen)
        assert f == Frozen(1) and hash(f) == hash(Frozen(1))
        with pytest.raises(dataclasses.FrozenInstanceError):
            f.x = 2
        assert loads_all('{"y": [1, 2], "x": 3}', FrozenSlotted) == FrozenSlotted(
            3, (1, 2)
        )

    def test_containers(self):
        text = '{"users": {"u": {"name": "n", "groups": []}}, "pairs": [["a", 1], ["b", 2]], "fixed": [1, "s", true]}'
        assert loads_all(text, Holder) == Holder(
            {"u": User("n", [])}, [("a", 1), ("b", 2)], (1, "s", True)
        )

    def test_classvar_and_init_false(self):
        @dataclass
        class C:
            kind: ClassVar[str] = "cls"
            x: int
            computed: int = field(init=False, default=7)
            made: list = field(init=False, default_factory=lambda: ["made"])
            later: int = field(init=False)

            def __post_init__(self):
                self.later = self.x * 2

        c = loads_all(
            '{"x": 3, "kind": "input", "computed": 1, "made": 2, "later": 3}', C
        )
        assert (c.x, c.computed, c.made, c.later) == (3, 7, ["made"], 6)
        assert C.kind == "cls"
        assert vars(c) == vars(C(3))

        @dataclass(slots=True)
        class S:
            x: int
            computed: int = field(init=False, default=7)

        assert loads_all('{"x": 1, "computed": 5}', S).computed == 7

        # __init__ of a subclass without slots=True does not assign the inherited default
        @dataclass
        class Sub(S):
            y: int = 0

        assert not hasattr(Sub(1), "computed")
        for inp in ('{"x": 1}', b'{"x": 1}'):
            assert not hasattr(ssrjson.loads(inp, type=Sub), "computed")

    def test_bypasses_init_new_and_setattr(self):
        calls = []

        @dataclass
        class Custom:
            x: int

            def __new__(cls, *args, **kwargs):
                calls.append("new")
                return super().__new__(cls)

            def __init__(self, x):
                calls.append("init")
                self.x = x

            def __setattr__(self, name, value):
                calls.append("setattr")
                object.__setattr__(self, name, value)

        assert loads_all('{"x": 1}', Custom).x == 1
        assert calls == []

    def test_post_init_order(self):
        events = []

        @dataclass
        class P:
            a: int
            b: list = field(default_factory=lambda: events.append("factory") or [])

            def __post_init__(self):
                events.append(("post_init", self.a, self.b))

        ssrjson.loads('{"a": 1}', type=P)
        assert events == ["factory", ("post_init", 1, [])]

    def test_empty_dataclass(self):
        @dataclass
        class Empty:
            pass

        assert loads_all('{"x": [1]}', Empty) == Empty()
        assert loads_all("[{}]", list[Empty]) == [Empty()]


# Skipped values are validated without being built; they must be accepted exactly when loads() accepts them.
SKIP_CASES = [
    '"plain"',
    '""',
    '"esc \\" \\\\ \\/ \\b \\f \\n \\r \\t"',
    '"\\u00e9\\u4e2d"',
    '"\\ud83d\\ude00"',
    '"é中😀 mixed ascii"',
    '"' + "x" * 200 + '"',
    '"' + "中" * 100 + '"',
    '"' + "é" * 70 + "\\n" + "😀" * 40 + '"',
    '"\\x"',
    '"\\u12"',
    '"\\u12g4"',
    '"\\ud800"',
    '"\\ud800\\u0041"',
    '"\\udc00"',
    '"\\ud800x"',
    '"bad \x01 ctl"',
    '"tab\tin"',
    '"unterminated',
    '"\\',
    '"\\u',
    "0",
    "-0",
    "7",
    "-12",
    "123456789012345678901234567890",
    "0.5",
    "-0.5e-3",
    "1E+2",
    "1e999",
    "1.5E-999",
    "01",
    "1.",
    "-",
    "1e",
    "1e+",
    ".5",
    "+1",
    "--1",
    "1.e5",
    "0x10",
    "-Infinity",
    "Infinity",
    "NaN",
    "-NaN",
    "nan",
    "true",
    "false",
    "null",
    "tru",
    "nul",
    "[]",
    "{}",
    '[1, "a", {"b": [null]}]',
    '{"k": {"k": "v"}}',
    "[1,]",
    '{"a":}',
    '{"a" 1}',
    "{1: 2}",
    "[1 2]",
    '{"a": 1,}',
    '{"\\x": 1}',
    '{"\\u00e9": "\\u00e9"}',
]
SKIP_BYTES_CASES = [
    b'"\xc3\xa9"',
    b'"\xc0\x80"',
    b'"\xed\xa0\x80"',
    b'"\xe4\xb8"',
    b'"\xe4\xb8\xad\xff"',
    b'"\xf0\x9f\x98\x80"',
    b'"\xf4\x90\x80\x80"',
    b'"\x80"',
    b'{"\xe4\xb8\xad": 1}',
    b'"\xe4\xb8',
]


class TestSkipEquivalence:
    @staticmethod
    def _check(value):
        # str values are also checked as UTF-8; bytes values need not be valid UTF-8
        if isinstance(value, bytes):
            wrapped = b'{"name": "a", "x": ' + value + b', "groups": []}'
            forms = [(value, wrapped)]
        else:
            wrapped = '{"name": "a", "x": ' + value + ', "groups": []}'
            forms = [(value, wrapped), (value.encode(), wrapped.encode())]
        for plain, typed in forms:
            assert _accepts(lambda: ssrjson.loads(typed, type=User)) == _accepts(
                lambda: ssrjson.loads(plain)
            ), typed

    def test_cases(self):
        for value in SKIP_CASES:
            self._check(value)
            self._check("[" + value + "]")
            self._check('{"k": ' + value + "}")
        for value in SKIP_BYTES_CASES:
            self._check(value)

    def test_skipped_strings_in_wide_inputs(self):
        for prefix in ["é", "中", "😀"]:
            for value in SKIP_CASES:
                text = '{"name": "' + prefix + '", "x": ' + value + ', "groups": []}'
                expected = _accepts(lambda: ssrjson.loads(value))
                assert _accepts(lambda: ssrjson.loads(text, type=User)) == expected, (
                    text
                )

    def test_random_mutations(self):
        import random

        rng = random.Random(1234)
        base = '{"name": "n\\u00e9", "x": [1, -2.5e3, "s\\n", {"k": [true, null, "中"]}], "groups": ["g"]}'
        alphabet = list('"\\{}[],:01-.eE+ ntrufalsux中é') + ["\\u", "\\ud800", "\x01"]
        for _ in range(3000):
            chars = list(base)
            for _ in range(rng.randint(1, 3)):
                i = rng.randrange(len(chars))
                op = rng.random()
                if op < 0.4:
                    chars[i] = rng.choice(alphabet)
                elif op < 0.7:
                    del chars[i]
                else:
                    chars.insert(i, rng.choice(alphabet))
            text = "".join(chars)
            plain = _accepts(lambda: ssrjson.loads(text))
            for inp in (text, text.encode()):
                assert (
                    _accepts(lambda: ssrjson.loads(inp, type=dict[str, Any])) == plain
                ), text
                if not plain:
                    # an input the plain decoder rejects is rejected however it is typed
                    with pytest.raises(JSONDecodeError):
                        ssrjson.loads(inp, type=User)


class TestKeyMatching:
    def test_near_miss_keys(self):
        text = '{"nam": 1, "names": 2, "name ": 3, "Name": 4, "name": "ok", "groupsx": 5, "groups": []}'
        assert loads_all(text, User) == User("ok", [])

    def test_non_ascii_and_escaped_field_names(self):
        @dataclass
        class Wide:
            名前: str
            é: int = 0

        assert loads_all('{"名前": "a", "é": 2}', Wide) == Wide("a", 2)
        assert loads_all('{"\\u540d\\u524d": "b", "\\u00e9": 3}', Wide) == Wide("b", 3)
        assert loads_all('{"n\\u0061me": "c", "groups": []}', User) == User("c", [])

    def test_init_false_in_order(self):
        @dataclass
        class Mixed:
            a: int
            hidden: int = field(init=False, default=0)
            b: int = 0

        assert loads_all('{"a": 1, "hidden": 5, "b": 2}', Mixed) == Mixed(1, 2)
        assert loads_all('{"a": 1, "hidden": 5, "b": 2}', Mixed).hidden == 0


class TestErrors:
    def test_paths(self):
        cases = [
            (
                '[{"name": "a", "groups": ["x", 1]}]',
                list[User],
                r"expected str, got int at \$\[0\]\.groups\[1\], at position 31",
            ),
            (
                '{"users": {"k": {"name": 5, "groups": []}}, "pairs": [], "fixed": [1, "", true]}',
                Holder,
                r"at \$\.users\['k'\]\.name,",
            ),
            (
                '{"users": {}, "pairs": [["a", "b"]], "fixed": [1, "", true]}',
                Holder,
                r"expected int, got str at \$\.pairs\[0\]\[1\]",
            ),
            (
                '{"users": {}, "pairs": [], "fixed": [1, "", true, 4]}',
                Holder,
                r"expected tuple of length 3, got more items at \$\.fixed",
            ),
            (
                '{"users": {}, "pairs": [], "fixed": [1, ""]}',
                Holder,
                r"expected tuple of length 3, got 2 at \$\.fixed",
            ),
            (
                '{"name": "a", "groups": {}}',
                User,
                r"expected list, got dict at \$\.groups",
            ),
            (
                '{"name": "a", "groups": [], "email": []}',
                User,
                r"expected str \| None, got list at \$\.email",
            ),
            ("[1]", User, r"expected User, got list at \$, at position 0"),
        ]
        for text, tp, pattern in cases:
            raises_all(text, tp, pattern)

    def test_position_in_non_ascii_str(self):
        # character offsets for str input, byte offsets for bytes
        with pytest.raises(JSONDecodeError, match="at position 7"):
            ssrjson.loads('["中文", 1]', type=list[str])
        with pytest.raises(JSONDecodeError, match="at position 11"):
            ssrjson.loads('["中文", 1]'.encode(), type=list[str])

    def test_unsupported_annotations(self):
        T = typing.TypeVar("T")

        @dataclass
        class WithInitVar:
            x: int
            y: InitVar[int] = 0

        @dataclass
        class Native(Exception):
            x: int

        @dataclass
        class BadField:
            x: set[int]

        unsupported = [
            int | str,
            Union[int, str, None],
            set[int],
            dict[int, int],
            typing.Dict[int, str],
            typing.Literal[1],
            T,
            bytes,
            object,
            "User",
            1,
            tuple[int, ..., int],
            list[int, str],
            WithInitVar,
            Native,
            BadField,
            list[BadField],
        ]
        for tp in unsupported:
            with pytest.raises(TypeError):
                ssrjson.loads("[]", type=tp)
        assert "__ssrjson_schema__" not in BadField.__dict__

    def test_abstract(self):
        import abc

        @dataclass
        class Abstract(abc.ABC):
            x: int

            @abc.abstractmethod
            def f(self): ...

        with pytest.raises(TypeError, match="abstract"):
            ssrjson.loads('{"x": 1}', type=Abstract)

    def test_callback_exceptions_propagate(self):
        class Boom(Exception):
            pass

        def factory():
            raise Boom("factory")

        @dataclass
        class F:
            x: list = field(default_factory=factory)

        @dataclass
        class P:
            x: int

            def __post_init__(self):
                raise Boom("post_init")

        with pytest.raises(Boom, match="factory"):
            ssrjson.loads("[{}]", type=list[F])
        with pytest.raises(Boom, match="post_init"):
            ssrjson.loads('{"x": 1}', type=P)
        assert ssrjson.loads('{"x": [1]}', type=F) == F([1])

    def test_unresolvable_forward_ref(self):
        @dataclass
        class Fwd:
            x: "DoesNotExist"  # noqa: F821

        with pytest.raises(NameError):
            ssrjson.loads("{}", type=Fwd)


class TestHooksRemoved:
    @pytest.mark.parametrize("name", ["object_hook", "array_hook"])
    @pytest.mark.parametrize("value", [None, lambda x: x, 1])
    def test_rejected(self, name, value):
        for strict in (False, True):
            ssrjson.strict_argparse(strict)
            try:
                with pytest.raises(TypeError, match=f"no longer accepts '{name}'"):
                    ssrjson.loads("[]", **{name: value})
                with pytest.raises(TypeError, match=f"no longer accepts '{name}'"):
                    ssrjson.loads(b"{}", type=dict, **{name: value})
            finally:
                ssrjson.strict_argparse(False)


class TestReentrancy:
    def test_nested_loads_from_post_init(self):
        inner = json.dumps({"x": list(range(2000))})

        @dataclass
        class Inner:
            x: list[int]

        @dataclass
        class Outer:
            text: str
            parsed: Any = None

            def __post_init__(self):
                self.parsed = ssrjson.loads(self.text, type=Inner)
                assert ssrjson.loads(self.text) == json.loads(self.text)

        text = json.dumps([{"text": inner}, {"text": '{"x": [1]}'}, {"text": inner}])
        result = loads_all(text, list[Outer])
        assert [r.parsed for r in result] == [
            Inner(list(range(2000))),
            Inner([1]),
            Inner(list(range(2000))),
        ]

    def test_recursion_limit(self):
        @dataclass
        class Loop:
            x: int

            def __post_init__(self):
                ssrjson.loads('{"x": 1}', type=Loop)

        with pytest.raises(RecursionError):
            ssrjson.loads('{"x": 1}', type=Loop)
        assert ssrjson.loads('{"a": [1]}', type=dict[str, list[int]]) == {"a": [1]}

    def test_threads_during_callback(self):
        import time

        results = []

        @dataclass
        class Slow:
            x: int

            def __post_init__(self):
                time.sleep(0.01)

        def worker():
            results.append(ssrjson.loads('[{"x": 1}, {"x": 2}]', type=list[Slow]))

        @dataclass
        class Spawner:
            x: int

            def __post_init__(self):
                t = threading.Thread(target=worker)
                t.start()
                time.sleep(0)
                t.join()

        result = ssrjson.loads('{"a": {"x": 3}}', type=dict[str, Spawner])
        assert list(result) == ["a"] and result["a"].x == 3
        assert [[s.x for s in r] for r in results] == [[1, 2]]


class TestCache:
    def test_published_on_class(self):
        ssrjson.loads('{"value": 1}', type=Node)
        schema = Node.__dict__["__ssrjson_schema__"]
        ssrjson.loads('[{"value": 1}]', type=list[Node])
        assert Node.__dict__["__ssrjson_schema__"] is schema

        # a subclass inherits the attribute but gets its own schema
        @dataclass
        class SubNode(Node):
            extra: str = "e"

        assert ssrjson.loads('{"value": 1, "extra": "x"}', type=SubNode) == SubNode(
            1, [], "x"
        )
        assert SubNode.__dict__["__ssrjson_schema__"] is not schema

    def test_reclaimed(self):
        def make():
            @dataclass
            class Tmp:
                x: int
                self_ref: "list[Any]" = field(default_factory=list)

            assert ssrjson.loads('[{"x": 1}]', type=list[Tmp])[0].x == 1
            assert "__ssrjson_schema__" in Tmp.__dict__
            return weakref.ref(Tmp)

        ref = make()
        gc.collect()
        assert ref() is None

    def test_publish_rollback(self):
        class Meta(type):
            @property
            def __ssrjson_schema__(cls):
                return None

            @__ssrjson_schema__.setter
            def __ssrjson_schema__(cls, value):
                raise RuntimeError("no schema here")

        @dataclass
        class Second(metaclass=Meta):
            x: int

        @dataclass
        class First:
            second: Second

        with pytest.raises(RuntimeError, match="no schema here"):
            ssrjson.loads('{"second": {"x": 1}}', type=First)
        assert "__ssrjson_schema__" not in First.__dict__

    def test_concurrent_first_compile(self):
        text = '{"b": [{"a": {"b": [], "n": 2}, "s": "x"}, {}], "n": 1}'
        for _ in range(5):
            # fresh classes each round; B finds A through the module globals
            @dataclass
            class B:
                a: "_ConcurrentA | None" = None
                s: str = ""

            @dataclass
            class A:
                b: list[B]
                n: int = 0

            globals()["_ConcurrentA"] = A
            n_threads = 8
            barrier = threading.Barrier(n_threads)
            errors = []
            results = []

            def worker():
                try:
                    barrier.wait()
                    for _ in range(50):
                        results.append(ssrjson.loads(text, type=A))
                except BaseException as e:  # pylint: disable=broad-exception-caught
                    errors.append(e)

            threads = [threading.Thread(target=worker) for _ in range(n_threads)]
            for t in threads:
                t.start()
            for t in threads:
                t.join()
            assert not errors, errors
            expected = A([B(A([], 2), "x"), B()], 1)
            assert len(results) == n_threads * 50
            assert all(r == expected for r in results)
            schema = A.__dict__["__ssrjson_schema__"]
            ssrjson.loads(text, type=A)
            assert A.__dict__["__ssrjson_schema__"] is schema


class TestDepth:
    @staticmethod
    def _nesting(value):
        # iterative: == on 1024-deep lists overflows the recursion limit of older Pythons
        depth = 0
        while isinstance(value, list):
            depth += 1
            assert len(value) <= 1
            value = value[0] if value else None
        return depth

    def test_container_limit(self):
        for depth in [31, 32, 33, 64, 1024]:
            text = "[" * depth + "]" * depth
            assert self._nesting(ssrjson.loads(text, type=list)) == depth
            assert self._nesting(ssrjson.loads(text.encode(), type=list[Any])) == depth
        text = "[" * 1025 + "]" * 1025
        with pytest.raises(JSONDecodeError, match="max recursion exceeded"):
            ssrjson.loads(text)
        with pytest.raises(JSONDecodeError, match="max recursion exceeded"):
            ssrjson.loads(text, type=list)

    def test_deep_dataclass(self):
        depth = 1000
        text = (
            '{"value": 0, "children": [' * (depth // 2)
            + '{"value": 1}'
            + "]}" * (depth // 2)
        )
        node = ssrjson.loads(text, type=Node)
        for _ in range(depth // 2):
            node = node.children[0]
        assert node == Node(1)
        deeper = '{"value": 0, "children": [' * 600 + "]}" * 600
        with pytest.raises(JSONDecodeError, match="max recursion exceeded"):
            ssrjson.loads(deeper, type=Node)

    def test_deep_skipped_field(self):
        text = '{"name": "a", "groups": [], "skip": ' + "[" * 1000 + "]" * 1000 + "}"
        assert ssrjson.loads(text, type=User) == User("a", [])
        text = '{"name": "a", "groups": [], "skip": ' + "[" * 1024 + "]" * 1024 + "}"
        with pytest.raises(JSONDecodeError, match="max recursion exceeded"):
            ssrjson.loads(text, type=User)
