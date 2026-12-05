# SPDX-License-Identifier: (Apache-2.0 OR MIT)
# Imported by the C extension the first time loads() needs typing objects or a dataclass description.

import dataclasses
import typing

Any = typing.Any
Union = typing.Union
AnnotatedAlias = type(typing.Annotated[int, 0])
MISSING = dataclasses.MISSING


def dataclass_fields(cls):
    """Return ((name, hint, init, default, default_factory), ...) and whether cls has __post_init__."""
    hints = typing.get_type_hints(cls)
    for name in cls.__dataclass_fields__:
        hint = hints.get(name)
        if hint is dataclasses.InitVar or isinstance(hint, dataclasses.InitVar):
            raise TypeError(
                f"InitVar field {cls.__qualname__}.{name} is not supported by ssrjson.loads()"
            )
    # __init__ only assigns an init=False default in a slots class; otherwise it stays a class attribute
    slots = "__slots__" in cls.__dict__
    return tuple(
        (
            f.name,
            hints[f.name],
            bool(f.init),
            f.default if f.init or slots else MISSING,
            f.default_factory,
        )
        for f in dataclasses.fields(cls)
    ), hasattr(cls, "__post_init__")
