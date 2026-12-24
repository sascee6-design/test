#!/usr/bin/env python3
"""Пустая игра на Python: чёрный экран на весь экран (fullscreen).

Запуск:
    python main.py                                   # полноэкранный чёрный экран
    python main.py --windowed                        # окно 1280x720 (для отладки)
    python main.py --screenshot screenshots/000.png  # сохранить кадр и выйти
    python main.py --duration 5                      # выйти через 5 секунд

Выход из полноэкранного режима: ESC или Q (или Alt+F4).
"""

from __future__ import annotations

import argparse
import os
import sys
import time

VERSION = "0.1.0"

# Цвет фона — чистый чёрный.
BG_COLOR = (0, 0, 0)
WINDOW_TITLE = "Empty Game"


def parse_size(text: str) -> tuple[int, int]:
    """Разбирает строку вида '1920x1080' в кортеж (ширина, высота)."""
    normalized = text.lower().replace("х", "x").replace("*", "x")
    for sep in ("x", ",", ":"):
        if sep in normalized:
            width, height = normalized.split(sep, 1)
            break
    else:
        raise argparse.ArgumentTypeError(f"не удалось понять размер: {text!r} (нужно 1920x1080)")
    try:
        w, h = int(width), int(height)
    except ValueError:
        raise argparse.ArgumentTypeError(f"не удалось понять размер: {text!r} (нужно 1920x1080)")
    if w <= 0 or h <= 0:
        raise argparse.ArgumentTypeError(f"размер должен быть положительным: {text!r}")
    return w, h


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="empty-game",
        description="Пустая игра: чёрный экран на весь экран.",
    )
    parser.add_argument(
        "--windowed",
        action="store_true",
        help="открыть окно вместо полноэкранного режима",
    )
    parser.add_argument(
        "--size",
        type=parse_size,
        default=None,
        help="размер в формате ШxВ, например 1920x1080 "
        "(разрешение фуллскрина или окна; по умолчанию — весь экран)",
    )
    parser.add_argument(
        "--fps",
        type=int,
        default=60,
        help="ограничение кадров в секунду (по умолчанию 60)",
    )
    parser.add_argument(
        "--frames",
        type=int,
        default=0,
        help="выйти после N кадров (0 — работать бесконечно)",
    )
    parser.add_argument(
        "--duration",
        type=float,
        default=0.0,
        help="выйти через N секунд (0 — работать бесконечно)",
    )
    parser.add_argument(
        "--screenshot",
        metavar="PATH",
        default=None,
        help="сохранить один кадр в PNG по пути PATH и выйти",
    )
    parser.add_argument(
        "--require-fullscreen",
        action="store_true",
        help="завершиться с ошибкой, если фуллскрин не удался (для CI)",
    )
    parser.add_argument(
        "--version",
        action="version",
        version=f"%(prog)s {VERSION}",
    )
    return parser


def headless_fallback() -> None:
    """Без дисплея (CI) включаем dummy-видеодрайвер, чтобы кадр всё равно снялся."""
    if "SDL_VIDEODRIVER" in os.environ:
        return
    if os.environ.get("DISPLAY") or os.environ.get("WAYLAND_DISPLAY"):
        return
    os.environ["SDL_VIDEODRIVER"] = "dummy"
    print("дисплей не найден — включаю SDL_VIDEODRIVER=dummy", file=sys.stderr)


def create_screen(pygame, args, fullscreen: bool):
    """Создаёт поверхность экрана: фуллскрин по умолчанию, окно при --windowed."""
    fallback_size = args.size or (1280, 720)

    if not fullscreen:
        return pygame.display.set_mode(fallback_size)

    # Пустой размер (0, 0) => SDL сам возьмёт разрешение рабочего стола.
    requested = args.size or (0, 0)
    try:
        screen = pygame.display.set_mode(requested, pygame.FULLSCREEN)
    except pygame.error as exc:  # например, драйвер не умеет фуллскрин
        print(f"фуллскрин недоступен ({exc}), открываю окно", file=sys.stderr)
        return pygame.display.set_mode(fallback_size)

    # Проверяем, что режим действительно полноэкранный.
    if not screen.get_flags() & pygame.FULLSCREEN:
        print("внимание: драйвер не подтвердил полноэкранный режим", file=sys.stderr)
    return screen


def save_screenshot(pygame, surface, path: str) -> str:
    directory = os.path.dirname(os.path.abspath(path))
    os.makedirs(directory, exist_ok=True)
    pygame.image.save(surface, path)
    width, height = surface.get_size()
    print(f"скриншот сохранён: {path} ({width}x{height})")
    return path


def run(args: argparse.Namespace) -> int:
    headless_fallback()

    try:
        import pygame
    except ImportError:
        print(
            "не найден pygame. Установите зависимости:\n"
            "    python -m pip install -r requirements.txt",
            file=sys.stderr,
        )
        return 1

    pygame.init()
    pygame.display.init()
    pygame.font.init()

    fullscreen = not args.windowed
    screen = create_screen(pygame, args, fullscreen)

    if fullscreen and args.require_fullscreen and not screen.get_flags() & pygame.FULLSCREEN:
        print("ОШИБКА: полноэкранный режим не включился", file=sys.stderr)
        pygame.quit()
        return 2

    width, height = screen.get_size()
    print(f"режим: {'fullscreen' if fullscreen else 'window'} {width}x{height}")

    pygame.display.set_caption(WINDOW_TITLE)
    if fullscreen:
        # В полноэкранном режиме курсор только мешает.
        pygame.mouse.set_visible(False)

    clock = pygame.time.Clock()
    started_at = time.monotonic()
    frames = 0
    running = True
    saved_to: str | None = None

    while running:
        # --- события ---------------------------------------------------
        for event in pygame.event.get():
            if event.type == pygame.QUIT:
                running = False
            elif event.type == pygame.KEYDOWN:
                if event.key in (pygame.K_ESCAPE, pygame.K_q):
                    running = False

        # --- update (игра пустая, обновлять нечего) --------------------
        # --- draw -------------------------------------------------------
        screen.fill(BG_COLOR)
        pygame.display.flip()

        frames += 1

        # --- условия выхода --------------------------------------------
        if args.screenshot and frames >= 1:
            saved_to = save_screenshot(pygame, screen, args.screenshot)
            running = False
        elif args.frames and frames >= args.frames:
            running = False
        elif args.duration and time.monotonic() - started_at >= args.duration:
            running = False

        clock.tick(max(1, args.fps))

    if args.screenshot and saved_to is None:
        save_screenshot(pygame, screen, args.screenshot)

    pygame.quit()
    return 0


def main(argv: list[str] | None = None) -> int:
    args = build_parser().parse_args(argv)
    try:
        return run(args)
    except KeyboardInterrupt:
        return 0


if __name__ == "__main__":
    raise SystemExit(main())
