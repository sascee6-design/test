"""Побайтовая сверка бэкендов: C, Cython и Python обязаны давать один кадр.

    python parity.py        # код возврата 1 при любом расхождении
"""

from __future__ import annotations

import hashlib

import layout as L
import render
import render_py

SIZES = ((1920, 1080), (1280, 720), (640, 360), (333, 777), (101, 97))
SELECTIONS = (-1, 0, 3)


def _hash(buf: bytearray) -> str:
    return hashlib.blake2b(bytes(buf), digest_size=8).hexdigest()


def _render(backend: str, lay: L.Layout, sel: int) -> bytearray:
    render.use(backend)
    buf = render.new_buffer(lay)
    render.draw(buf, lay, sel)
    return buf


def main() -> int:
    print(render.status())
    available = ["python"]
    if render._LIB is not None:
        available.append("c")
    if render._CYTHON is not None:
        available.append("cython")
    print(f"бэкенды для сверки: {', '.join(available)}\n")

    failures = 0
    for width, height in SIZES:
        lay = L.measure(width, height)
        for sel in SELECTIONS:
            reference = _render("python", lay, sel)
            ref_hash = _hash(reference)
            row = [f"{width}x{height} sel={sel:>2} python={ref_hash}"]
            for backend in available[1:]:
                other = _render(backend, lay, sel)
                same = other == reference
                row.append(f"{backend}={_hash(other)}{'' if same else ' РАСХОЖДЕНИЕ'}")
                if not same:
                    failures += 1
            print("  ".join(row))

    render.use("auto")
    print()
    if failures:
        print(f"ПРОВАЛ: расхождений {failures}")
        return 1
    print("OK: все бэкенды дают побайтно одинаковый кадр")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
