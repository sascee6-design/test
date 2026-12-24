"""Эталонный растеризатор на чистом Python — тот же кадр, что и C.

Используется как fallback, когда нативная библиотека не собрана, и как
эталон в tools/parity.py: вывод обязан совпадать с C побайтно.
Работает через срезы bytearray, без циклов по пикселям.
"""

import theme as T
from layout import Layout


def _rect(buf: bytearray, w: int, h: int,
          x: int, y: int, rw: int, rh: int, rgb: int) -> None:
    """Заливка прямоугольника в RGBA-буфере с отсечением по границам."""
    x0 = x if x > 0 else 0
    y0 = y if y > 0 else 0
    x1 = x + rw
    y1 = y + rh
    if x1 > w:
        x1 = w
    if y1 > h:
        y1 = h
    if x0 >= x1 or y0 >= y1:
        return

    pixel = bytes(((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF, 0xFF))
    row = pixel * (x1 - x0)
    span = len(row)
    stride = w * 4
    start = (y0 * w + x0) * 4
    for _ in range(y0, y1):
        buf[start:start + span] = row
        start += stride


def draw(buf: bytearray, lay: Layout, sel: int) -> None:
    """Рисует весь кадр в buf (RGBA8888, width*height*4 байт)."""
    w, h = lay.width, lay.height

    # 1. игровая зона справа — чистый чёрный
    _rect(buf, w, h, lay.panel_w, 0, w - lay.panel_w, h, T.GAME)
    # 2. панель
    _rect(buf, w, h, 0, 0, lay.panel_w, h, T.PANEL)
    # 3. разделитель
    _rect(buf, w, h, lay.panel_w - 1, 0, 1, h, T.BORDER)
    # 4. марка
    _rect(buf, w, h, lay.mark_x, lay.mark_y, lay.mark_size, lay.mark_size, T.ACCENT)
    # 5. волосяные линии
    _rect(buf, w, h, lay.item_x, lay.rule_header_y, lay.item_w, 1, T.BORDER)
    _rect(buf, w, h, lay.item_x, lay.rule_footer_y, lay.item_w, 1, T.BORDER)
    # 6. выбранный пункт
    if sel >= 0:
        y = lay.item_y0 + sel * lay.item_step
        _rect(buf, w, h, lay.item_x, y, lay.item_w, lay.item_h, T.SEL)
        _rect(buf, w, h, lay.item_x, y, 2, lay.item_h, T.ACCENT)
