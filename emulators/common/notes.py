import textwrap

WRAP = 63                 # NT_LINE_MAX in notes.h: bytes per line of the notices page


def wrap(text: str) -> str:
    """Keeps line breaks. Splits wider lines at spaces into parts of nearly equal length to avoid parts with only one word."""
    out = []
    for line in text.splitlines():
        size = len(line.encode())
        parts = -(-size // WRAP)
        indent = line[: len(line) - len(line.lstrip())]
        out += textwrap.wrap(line, min(WRAP, -(-size // parts) + 6), break_long_words=True, subsequent_indent=indent) if parts > 1 else [line]
    return "\n".join(out)
