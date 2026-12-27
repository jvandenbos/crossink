"""Use byte copies for unaligned loads in the pinned JPEGDEC and AnimatedGIF headers."""
from pathlib import Path


def patch_reads(header):
    # Some architectures allow unaligned machine loads, but a typed pointer
    # dereference at the same address is still undefined in C and C++.
    path = Path(header)
    text = path.read_text(encoding="utf-8")
    changed = text
    for bits in (16, 32, 64):
        token = f"*(uint{bits}_t *)p"
        if token not in changed:
            continue
        helper = f"crossink_{path.stem}_read{bits}"
        declaration = (
            f"static inline uint{bits}_t {helper}(const void* p) {{\n"
            f"    uint{bits}_t value;\n"
            "    __builtin_memcpy(&value, p, sizeof(value));\n"
            "    return value;\n}\n"
        )
        marker = "#define INTELSHORT(p)"
        start = changed.index(marker)
        # The GIF header defines the same macros on both branches. Put the
        # helper before the word width conditional so both paths see it.
        if path.stem == "AnimatedGIF":
            start = changed.rindex("#if (INTPTR_MAX == INT64_MAX)", 0, start)
        changed = changed[:start] + declaration + changed[start:].replace(token, f"{helper}(p)")
    if changed != text:
        path.write_text(changed, encoding="utf-8")
