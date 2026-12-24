"""Геометрия кадра — единственный источник истины для Python, C и Cython.

Только целочисленная арифметика (промилле), никакой плавающей точки:
один и тот же кадр получается побайтно на любом бэкенде и на любой машине.
"""

from typing import NamedTuple

import theme as T


class Layout(NamedTuple):
    width: int
    height: int
    panel_w: int        # сайдбар: 33.3% ширины, 100% высоты
    pad_x: int
    # шапка
    mark_x: int
    mark_y: int
    mark_size: int
    word_x: int
    word_y: int
    sub_x: int
    sub_y: int
    # волосяные линии
    rule_header_y: int
    rule_footer_y: int
    # меню
    item_x: int
    item_w: int
    item_h: int
    item_y0: int
    item_step: int
    item_text_x: int
    # подвал
    footer_x: int
    footer_text_y: int
    # кегли
    title_px: int
    body_px: int
    small_px: int


def sidebar_width(width: int) -> int:
    """Ровно 33.3% ширины — целочисленно, без округлений в пользу панели."""
    return width * T.SIDEBAR_NUM // T.SIDEBAR_DEN


def measure(width: int, height: int) -> Layout:
    """Линейный расчёт всей сетки за один проход: 20 умножений и сдвигов."""
    w = width
    h = height

    panel_w = sidebar_width(w)
    pad_x = max(8, panel_w * T.PAD_X_PM // 1000)

    title_px = max(10, h * T.FONT_TITLE_PM // 1000)
    body_px = max(9, h * T.FONT_BODY_PM // 1000)
    small_px = max(8, h * T.FONT_SMALL_PM // 1000)

    title_line = title_px * 13 // 10
    small_line = small_px * 13 // 10

    mark_size = max(6, h * T.MARK_PM // 1000)
    header_y = h * T.TITLE_Y_PM // 1000

    word_x = pad_x + mark_size + pad_x // 2
    word_y = header_y
    mark_y = header_y + (title_line - mark_size) // 2

    sub_x = word_x
    sub_y = header_y + title_line + h * 8 // 1000

    rule_header_y = sub_y + small_line + h * T.RULE_GAP_PM // 1000

    item_h = max(18, h * T.ITEM_H_PM // 1000)
    item_step = item_h + max(2, h * T.ITEM_GAP_PM // 1000)
    item_x = pad_x
    item_w = max(32, panel_w - 2 * pad_x)
    item_y0 = h * T.MENU_Y_PM // 1000
    item_text_x = item_x + max(6, pad_x // 2)

    rule_footer_y = h * T.FOOTER_PM // 1000
    footer_x = pad_x
    footer_text_y = rule_footer_y + h * 12 // 1000

    return Layout(
        width=w,
        height=h,
        panel_w=panel_w,
        pad_x=pad_x,
        mark_x=pad_x,
        mark_y=mark_y,
        mark_size=mark_size,
        word_x=word_x,
        word_y=word_y,
        sub_x=sub_x,
        sub_y=sub_y,
        rule_header_y=rule_header_y,
        rule_footer_y=rule_footer_y,
        item_x=item_x,
        item_w=item_w,
        item_h=item_h,
        item_y0=item_y0,
        item_step=item_step,
        item_text_x=item_text_x,
        footer_x=footer_x,
        footer_text_y=footer_text_y,
        title_px=title_px,
        body_px=body_px,
        small_px=small_px,
    )


def item_y(lay: Layout, index: int) -> int:
    """Верх прямоугольника пункта меню."""
    return lay.item_y0 + index * lay.item_step


def item_text_y(lay: Layout, index: int, text_h: int) -> int:
    """Вертикальный центр текста внутри пункта."""
    return item_y(lay, index) + (lay.item_h - text_h) // 2
