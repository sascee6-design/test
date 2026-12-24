"""Растеризатор: выбирает самый быстрый доступный бэкенд.

Приоритет:
  1. blackengine — Cython-модуль над тем же C-ядром (нативный вызов без ctypes);
  2. libblackrender.so через ctypes — то же C-ядро, ноль зависимостей;
  3. render_py — эталонный Python-бэкенд (побайтно тот же кадр, медленнее).

Горячий путь: один вызов C на кадр, ноль аллокаций в Python-слое.
"""

import ctypes
import os

import theme as T
from layout import Layout

ROOT = os.path.dirname(os.path.abspath(__file__))

_LIB_PATHS = (
    os.path.join(ROOT, "build", "native", "libblackrender.so"),
    os.path.join(ROOT, "native", "libblackrender.so"),
)

_GEOM_NAMES = (
    "width", "height", "panel_w",
    "item_x", "item_w", "item_h", "item_y0", "item_step", "sel",
    "mark_x", "mark_y", "mark_size",
    "rule_header_y", "rule_footer_y",
    "c_panel", "c_sel", "c_border", "c_accent", "c_game",
)


class _Geom(ctypes.Structure):
    """Зеркало br_geom из native/render.h — порядок полей обязан совпадать."""

    _fields_ = [
        (name, ctypes.c_uint32 if name.startswith("c_") else ctypes.c_int32)
        for name in _GEOM_NAMES
    ]


assert len(_Geom._fields_) == 19, "ABI: br_geom должен содержать 19 полей"


def geom_values(lay: Layout, sel: int) -> tuple:
    """Плоский кортеж значений br_geom: единственный источник истины для C."""
    return (
        lay.width, lay.height, lay.panel_w,
        lay.item_x, lay.item_w, lay.item_h, lay.item_y0, lay.item_step, sel,
        lay.mark_x, lay.mark_y, lay.mark_size,
        lay.rule_header_y, lay.rule_footer_y,
        T.PANEL, T.SEL, T.BORDER, T.ACCENT, T.GAME,
    )


def new_buffer(lay: Layout) -> bytearray:
    """Один буфер RGBA на кадр: выделяется ровно один раз при старте."""
    return bytearray(lay.width * lay.height * 4)


def _load_c_library():
    for path in _LIB_PATHS:
        if not os.path.exists(path):
            continue
        try:
            lib = ctypes.CDLL(path)
        except OSError:
            continue
        lib.br_draw.argtypes = (ctypes.c_void_p, ctypes.POINTER(_Geom))
        lib.br_draw.restype = None
        return lib
    return None


def _load_cython():
    try:
        import blackengine  # type: ignore[import-not-found]
    except Exception:
        return None
    return blackengine if hasattr(blackengine, "draw") else None


_LIB = _load_c_library()
_CYTHON = _load_cython()

BACKEND = "python"
_draw = None


def _draw_ctypes(buf: bytearray, lay: Layout, sel: int) -> None:
    ptr = ctypes.c_void_p(ctypes.addressof(ctypes.c_char.from_buffer(buf)))
    _LIB.br_draw(ptr, ctypes.byref(_Geom(*geom_values(lay, sel))))


def _draw_cython(buf: bytearray, lay: Layout, sel: int) -> None:
    _CYTHON.draw(buf, geom_values(lay, sel))


def _draw_python(buf: bytearray, lay: Layout, sel: int) -> None:
    import render_py

    render_py.draw(buf, lay, sel)


def use(backend: str = "auto") -> str:
    """Выбирает бэкенд; возвращает его имя. 'auto' — самый быстрый из доступных."""
    global BACKEND, _draw

    if backend in ("auto", "cython") and _CYTHON is not None:
        BACKEND, _draw = "cython", _draw_cython
    elif backend in ("auto", "c") and _LIB is not None:
        BACKEND, _draw = "c", _draw_ctypes
    else:
        BACKEND, _draw = "python", _draw_python
    return BACKEND


def draw(buf: bytearray, lay: Layout, sel: int) -> None:
    """Рисует весь кадр в buf. Один вызов нативного кода, без промежуточных копий."""
    if _draw is None:
        use()
    _draw(buf, lay, sel)


def status() -> str:
    return (
        f"бэкенд: {BACKEND}\n"
        f"  Cython-модуль: {'да' if _CYTHON is not None else 'нет'}\n"
        f"  C-библиотека:  {_LIB._name if _LIB is not None else 'нет'}"
    )


use()
