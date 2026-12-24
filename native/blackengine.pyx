# cython: language_level=3, boundscheck=False, wraparound=False, cdivision=True
# cython: initializedcheck=False, nonecheck=False, embedsignature=True
#
# Cython-обёртка над тем же C-ядром (native/render.c).
# Вызывается из render.py, если модуль собран; иначе используется ctypes.

"""Нативный ускоритель растеризатора: один вызов C на кадр."""

from libc.stdint cimport int32_t, uint32_t, uint8_t

cdef extern from "render.h":
    ctypedef struct br_geom:
        int32_t width
        int32_t height
        int32_t panel_w
        int32_t item_x
        int32_t item_w
        int32_t item_h
        int32_t item_y0
        int32_t item_step
        int32_t sel
        int32_t mark_x
        int32_t mark_y
        int32_t mark_size
        int32_t rule_header_y
        int32_t rule_footer_y
        uint32_t c_panel
        uint32_t c_sel
        uint32_t c_border
        uint32_t c_accent
        uint32_t c_game

    void br_draw(uint8_t *pixels, const br_geom *g)
    const char *br_version()


def version() -> str:
    """Версия C-ядра."""
    return br_version().decode()


def draw(unsigned char[::1] buf, tuple values) -> None:
    """Рисует кадр в buf (RGBA8888). values — 19 полей br_geom по порядку."""
    cdef br_geom g
    cdef Py_ssize_t size = buf.shape[0]

    if len(values) != 19:
        raise ValueError("br_geom: ожидалось 19 полей")

    g.width = values[0]
    g.height = values[1]
    g.panel_w = values[2]
    g.item_x = values[3]
    g.item_w = values[4]
    g.item_h = values[5]
    g.item_y0 = values[6]
    g.item_step = values[7]
    g.sel = values[8]
    g.mark_x = values[9]
    g.mark_y = values[10]
    g.mark_size = values[11]
    g.rule_header_y = values[12]
    g.rule_footer_y = values[13]
    g.c_panel = values[14]
    g.c_sel = values[15]
    g.c_border = values[16]
    g.c_accent = values[17]
    g.c_game = values[18]

    if size < <Py_ssize_t>g.width * g.height * 4:
        raise ValueError("буфер меньше кадра (нужен width*height*4 байт)")

    br_draw(&buf[0], &g)
