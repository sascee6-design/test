"""Замер производительности: C-ядро против эталонного Python.

    python bench.py            # 1920x1080
    python bench.py 3840 2160  # 4K
"""

from __future__ import annotations

import sys
import time

import layout as L
import render
import render_py


def _time(fn, buf, lay, sel, reps: int, rounds: int = 3) -> float:
    """Лучшее время из rounds замеров — устойчиво к шуму планировщика."""
    fn(buf, lay, sel)  # прогрев
    best = float("inf")
    for _ in range(rounds):
        start = time.perf_counter()
        for _ in range(reps):
            fn(buf, lay, sel)
        best = min(best, (time.perf_counter() - start) / reps)
    return best


def run(width: int = 1920, height: int = 1080, reps: int = 300) -> int:
    render.use("auto")
    lay = L.measure(width, height)
    buf = render.new_buffer(lay)
    sel = 1
    mpx = width * height / 1.0e6

    native_ms = _time(render.draw, buf, lay, sel, reps) * 1000.0
    py_reps = max(3, min(10, reps))
    python_ms = _time(render_py.draw, buf, lay, sel, py_reps) * 1000.0

    print(f"кадр {width}x{height} ({mpx:.2f} Мпикс), сайдбар {lay.panel_w} px "
          f"({lay.panel_w * 100.0 / width:.1f}%)")
    print(render.status())
    print()
    for name, ms in ((f"native ({render.BACKEND})", native_ms), ("python (эталон)", python_ms)):
        print(f"{name:>18}: {ms:8.3f} мс/кадр  {mpx / (ms / 1000.0):9.1f} Мпикс/с  "
              f"{1000.0 / ms:9.0f} кадров/с")
    print(f"{'ускорение':>18}: {python_ms / native_ms:8.1f}x")
    return 0


if __name__ == "__main__":
    args = sys.argv[1:]
    if len(args) >= 2:
        raise SystemExit(run(int(args[0]), int(args[1])))
    raise SystemExit(run())
