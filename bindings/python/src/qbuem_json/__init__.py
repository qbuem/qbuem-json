"""Strict and fast JSON on top of the C++ library qbuem-json.

    loads(json)        text to Python objects
    dumps(obj)         Python objects to text; dumpb() for bytes
    parse(json)        reads a text and makes objects only of what you look at
    validate, canonicalize, diff, apply_patch
"""

from ._native import (JSONDecodeError, Value, apply_patch, canonicalize, diff, dumpb, dumps, loads,
                      parse, validate)

__version__ = "2.0.0"
__all__ = ["JSONDecodeError", "Value", "apply_patch", "canonicalize", "diff", "dumpb", "dumps",
           "loads", "parse", "validate"]
