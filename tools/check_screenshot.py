#!/usr/bin/env python3
"""Проверка скриншота: размер, монохромность, сайдбар 33.3%, чёрная игровая зона.

Структурные проверки идут по тем же целым числам, что и растеризатор
(layout.measure), поэтому не зависят от шрифтов на машине.

    python tools/check_screenshot.py screenshots/000.png 1920x1080
"""

from __future__ import annotations

import os
import sys

os.environ.setdefault("SDL_VIDEODRIVER", "dummy")
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

import pygame  # noqa: E402

import theme as T  # noqa: E402
from layout import measure, sidebar_width  # noqa: E402

MIN_GRAY_LEVELS = 6


def parse_size(text: str) -> tuple[int, int]:
    width, height = text.lower().split("x", 1)
    return int(width), int(height)


def check(path: str, expected: tuple[int, int] | None) -> int:
    if not os.path.isfile(path):
        print(f"ОШИБКА: файл не найден: {path}", file=sys.stderr)
        return 1

    pygame.init()
    surface = pygame.image.load(path)
    width, height = surface.get_size()
    raw = pygame.image.tostring(surface, "RGB")
    strides = width * 3

    problems: list[str] = []
    print(f"файл:   {path}")
    print(f"размер: {width}x{height}, {os.path.getsize(path)} байт")

    if expected is not None and (width, height) != expected:
        problems.append(f"ожидался размер {expected[0]}x{expected[1]}")

    # --- 1. монохром: у каждого пикселя R == G == B (сравнение срезов, не пикселей)
    monochrome = raw[0::3] == raw[1::3] == raw[2::3]
    print(f"монохром: {'да' if monochrome else 'НЕТ'}")
    if not monochrome:
        problems.append("на скриншоте есть цветные пиксели")

    # --- 2. сайдбар ровно 33.3% ширины
    lay = measure(width, height)
    panel = lay.panel_w
    if panel != sidebar_width(width):
        problems.append("ширина сайдбара не совпадает с 33.3%")
    if panel * 1000 > width * T.SIDEBAR_NUM or panel * 1000 < width * T.SIDEBAR_NUM - 1000:
        problems.append(f"сайдбар занимает {panel * 100 / width:.2f}%, а должен 33.3%")
    print(f"сайдбар: {panel} px ({panel * 100 / width:.2f}% ширины), "
          f"игровая зона: {width - panel} px ({(width - panel) * 100 / width:.2f}%)")

    # --- 3. игровая зона справа — чистый чёрный
    black = all(raw[y * strides + panel * 3:(y + 1) * strides].count(0) ==
                (width - panel) * 3 for y in range(height))
    print(f"игровая зона чёрная: {'да' if black else 'НЕТ'}")
    if not black:
        problems.append("в игровой зоне справа есть не чёрные пиксели")

    # --- 4. структурные пробы по геометрии
    def pixel(x: int, y: int) -> int:
        offset = y * strides + x * 3
        return (raw[offset] << 16) | (raw[offset + 1] << 8) | raw[offset + 2]

    probes = [
        ("фон панели", (0, height // 2), T.PANEL),
        ("разделитель", (panel - 1, height // 2), T.BORDER),
        ("граница игровой зоны", (panel, height // 2), T.GAME),
        ("марка в шапке", (lay.mark_x + lay.mark_size // 2,
                           lay.mark_y + lay.mark_size // 2), T.ACCENT),
        ("линия шапки", (lay.item_x + 5, lay.rule_header_y), T.BORDER),
        ("акцентная полоска", (lay.item_x, lay.item_y0 + lay.item_h // 2), T.ACCENT),
        ("подложка пункта", (lay.item_x + lay.item_w // 2, lay.item_y0 + 2), T.SEL),
        ("второй пункт", (lay.item_x + lay.item_w // 2,
                          lay.item_y0 + lay.item_step + 2), T.PANEL),
        ("линия футера", (lay.item_x + 5, lay.rule_footer_y), T.BORDER),
    ]
    for name, (x, y), want in probes:
        got = pixel(x, y)
        ok = got == want
        print(f"  {name:<20} ({x:>4},{y:>4}) = 0x{got:06X}"
              f"{'' if ok else f'  ожидалось 0x{want:06X}  ОШИБКА'}")
        if not ok:
            problems.append(f"проба «{name}» не совпала")

    # --- 5. интерфейс действительно отрисован
    levels = len(set(raw[0::3]))
    print(f"оттенков серого: {levels}")
    if levels < MIN_GRAY_LEVELS:
        problems.append("слишком мало оттенков — текст не отрисовался")

    pygame.quit()

    print()
    if problems:
        for problem in problems:
            print(f"ОШИБКА: {problem}", file=sys.stderr)
        return 1

    print("OK: монохром, сайдбар 33.3%, игровая зона чёрная, интерфейс на месте")
    return 0


def main(argv: list[str] | None = None) -> int:
    argv = list(sys.argv[1:] if argv is None else argv)
    path = argv[0] if argv else "screenshots/000.png"
    expected = parse_size(argv[1]) if len(argv) > 1 else None
    return check(path, expected)


if __name__ == "__main__":
    raise SystemExit(main())
