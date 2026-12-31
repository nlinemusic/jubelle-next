"""Translate malformed coordinator records without echoing private fields."""
from functools import wraps


def boundary(fn):
    @wraps(fn)
    def checked(*args, **kwargs):
        try:
            return fn(*args, **kwargs)
        except KeyError:
            raise ValueError(f"{fn.__name__}: required record field missing") from None
        except (AttributeError, TypeError, IndexError):
            raise ValueError(f"{fn.__name__}: invalid record structure") from None
    return checked
