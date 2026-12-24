#!/usr/bin/env python3
"""Проверка скриншота: файл существует, нужного размера и полностью чёрный.

Используется в GitHub Actions, но можно запускать и локально:

    python tools/check_screenshot.py screenshots/000.png 1920x1080
"""

from __future__ import annotations

import os
import sys

os.environ.setdefault("SDL_VIDEODRIVER", "dummy")

import pygame  # noqa: E402  (после установки переменной окружения)


def parse_size(text: str) -> tuple[int, int]:
    width, height = text.lower().split("x", 1)
    return int(width), int(height)


def main(argv: list[str] | None = None) -> int:
    argv = list(sys.argv[1:] if argv is None else argv)
    path = argv[0] if argv else "screenshots/000.png"
    expected = parse_size(argv[1]) if len(argv) > 1 else None

    if not os.path.isfile(path):
        print(f"ОШИБКА: файл не найден: {path}", file=sys.stderr)
        return 1

    pygame.init()
    surface = pygame.image.load(path)
    width, height = surface.get_size()
    print(f"файл: {path}")
    print(f"размер: {width}x{height}")
    print(f"вес: {os.path.getsize(path)} байт")

    ok = True

    if expected is not None and (width, height) != expected:
        print(f"ОШИБКА: ожидался размер {expected[0]}x{expected[1]}", file=sys.stderr)
        ok = False

    channels = pygame.image.tostring(surface, "RGB")
    brightest = max(channels) if channels else 255
    print(f"максимальная яркость канала: {brightest}")
    if brightest != 0:
        print("ОШИБКА: на скриншоте есть не чёрные пиксели", file=sys.stderr)
        ok = False

    pygame.quit()

    if ok:
        print("OK: скриншот чёрный и нужного размера")
        return 0

    return 1


if __name__ == "__main__":
    raise SystemExit(main())
