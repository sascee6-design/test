#!/usr/bin/env python3
"""EMPTY — минимальная игра: монохромный фуллскрин с боковым меню.

Слева — сайдбар ровно на 33.3% ширины и 100% высоты, справа — чистая чёрная
игровая зона. Весь кадр растеризует C-ядро (native/render.c) одним вызовом;
Python занимается только окном, событиями и кешем кадров.

    python main.py                    # фуллскрин
    python main.py --windowed         # окно (отладка)
    python main.py --screenshot screenshots/000.png
    python main.py --backend python   # форсировать эталонный Python-бэкенд
    python main.py --bench            # замер C против Python
"""

from __future__ import annotations

import argparse
import os
import sys
import time

import layout as L
import render
import theme as T

VERSION = "1.0.0"
CAPTION = "EMPTY"


# --------------------------------------------------------------------------- CLI
def parse_size(text: str) -> tuple[int, int]:
    normalized = text.lower().replace("х", "x").replace("*", "x")
    for sep in ("x", ",", ":"):
        if sep in normalized:
            width, height = normalized.split(sep, 1)
            try:
                w, h = int(width), int(height)
            except ValueError:
                break
            if w > 0 and h > 0:
                return w, h
    raise argparse.ArgumentTypeError(f"не удалось понять размер: {text!r} (нужно 1920x1080)")


def build_parser() -> argparse.ArgumentParser:
    p = argparse.ArgumentParser(
        prog="empty-game",
        description="EMPTY — монохромная пустая игра: сайдбар 33.3% слева, чёрная игровая зона.",
    )
    p.add_argument("--windowed", action="store_true", help="окно вместо фуллскрина")
    p.add_argument("--size", type=parse_size, default=None,
                   help="размер ШxВ (разрешение фуллскрина или окна)")
    p.add_argument("--fps", type=int, default=60, help="ограничение кадров в секунду")
    p.add_argument("--frames", type=int, default=0, help="выйти после N кадров")
    p.add_argument("--duration", type=float, default=0.0, help="выйти через N секунд")
    p.add_argument("--screenshot", metavar="PATH", default=None,
                   help="сохранить кадр в PNG и выйти")
    p.add_argument("--select", type=int, default=0, metavar="N",
                   help="изначально выбранный пункт меню (0..3)")
    p.add_argument("--backend", choices=("auto", "cython", "c", "python"), default="auto",
                   help="бэкенд растеризации (по умолчанию самый быстрый из доступных)")
    p.add_argument("--require-fullscreen", action="store_true",
                   help="завершиться с ошибкой, если фуллскрин не включился")
    p.add_argument("--print-backend", action="store_true", help="показать бэкенд и выйти")
    p.add_argument("--bench", action="store_true", help="замерить скорость и выйти")
    p.add_argument("--version", action="version", version=f"%(prog)s {VERSION}")
    return p


def headless_fallback() -> None:
    """Без дисплея (CI) включаем dummy-видеодрайвер — кадр снимется и так."""
    if "SDL_VIDEODRIVER" in os.environ:
        return
    if os.environ.get("DISPLAY") or os.environ.get("WAYLAND_DISPLAY"):
        return
    os.environ["SDL_VIDEODRIVER"] = "dummy"
    print("дисплей не найден — включаю SDL_VIDEODRIVER=dummy", file=sys.stderr)


def create_screen(pygame, args, fullscreen: bool):
    fallback = args.size or (1280, 720)
    if not fullscreen:
        return pygame.display.set_mode(fallback)
    try:
        # (0, 0) — разрешение рабочего стола, то есть настоящий фуллскрин.
        screen = pygame.display.set_mode(args.size or (0, 0), pygame.FULLSCREEN)
    except pygame.error as exc:
        print(f"фуллскрин недоступен ({exc}), открываю окно", file=sys.stderr)
        return pygame.display.set_mode(fallback)
    if not screen.get_flags() & pygame.FULLSCREEN:
        print("внимание: драйвер не подтвердил полноэкранный режим", file=sys.stderr)
    return screen


# ----------------------------------------------------------------------- шрифты
def pick_font(pygame, size: int):
    """Первый доступный системный шрифт; None — использовать встроенный."""
    for family in T.FONT_CANDIDATES:
        try:
            path = pygame.font.match_font(family)
        except Exception:
            path = None
        if path:
            font = pygame.font.Font(path, size)
            if font.metrics("И")[0] is not None:
                return font
    font = pygame.font.Font(None, size)
    return font if font.metrics("И")[0] is not None else None


class Painter:
    """Кеш текстовых поверхностей: каждый текст растеризуется ровно один раз."""

    def __init__(self, pygame):
        self._pygame = pygame
        self._fonts: dict[int, object] = {}
        self._text: dict[tuple, object] = {}
        self.cyrillic = True

    def font(self, size: int):
        f = self._fonts.get(size)
        if f is None:
            f = pick_font(self._pygame, size)
            self._fonts[size] = f if f is not None else False
            if f is None:
                self.cyrillic = False
                f = self._pygame.font.Font(None, size)
                self._fonts[size] = f
        return f

    def text(self, value: str, size: int, color: int):
        key = (value, size, color)
        surf = self._text.get(key)
        if surf is None:
            surf = self.font(size).render(value, True, rgb(color))
            self._text[key] = surf
        return surf

    def tracked(self, value: str, size: int, color: int, tracking: int):
        """Заглавные с разрядкой — для логотипа."""
        key = ("~", value, size, color, tracking)
        surf = self._text.get(key)
        if surf is not None:
            return surf
        letters = [self.text(ch, size, color) for ch in value]
        width = sum(s.get_width() for s in letters) + tracking * (len(letters) - 1)
        height = max(s.get_height() for s in letters)
        surf = self._pygame.Surface((width, height), self._pygame.SRCALPHA)
        x = 0
        for s in letters:
            surf.blit(s, (x, 0))
            x += s.get_width() + tracking
        self._text[key] = surf
        return surf


def rgb(value: int) -> tuple[int, int, int]:
    return ((value >> 16) & 0xFF, (value >> 8) & 0xFF, value & 0xFF)


# ------------------------------------------------------------------------- app
class App:
    def __init__(self, args: argparse.Namespace):
        self.args = args
        self.fullscreen = not args.windowed
        self.sel = max(0, min(T.MENU_COUNT - 1, args.select))
        self.running = True
        self.dirty = True
        self.frames = 0
        self.presented = 0
        self.screen = None
        self.lay = None
        self.buf = None
        self._frames: dict[int, object] = {}
        self.painter = None
        self.clock = None

    # -- подготовка ---------------------------------------------------------
    def open_display(self) -> int:
        import pygame

        self.pygame = pygame
        pygame.init()
        pygame.display.init()
        pygame.font.init()
        pygame.display.set_caption(CAPTION)

        self.screen = create_screen(pygame, self.args, self.fullscreen)
        if self.fullscreen and self.args.require_fullscreen:
            if not self.screen.get_flags() & pygame.FULLSCREEN:
                print("ОШИБКА: полноэкранный режим не включился", file=sys.stderr)
                return 2

        self.clock = pygame.time.Clock()
        self.painter = Painter(pygame)
        self.rebuild()
        return 0

    def rebuild(self) -> None:
        """Пересчёт геометрии и сброс кешей — только при смене размера/шрифтов."""
        width, height = self.screen.get_size()
        self.lay = L.measure(width, height)
        if self.buf is None or len(self.buf) != width * height * 4:
            self.buf = render.new_buffer(self.lay)
        self._frames.clear()
        self.painter._text.clear()
        self.dirty = True
        print(f"режим: {'fullscreen' if self.fullscreen else 'window'} {width}x{height}, "
              f"сайдбар {self.lay.panel_w} px ({self.lay.panel_w * 100 // width}%), "
              f"бэкенд: {render.BACKEND}")

    def labels(self) -> tuple:
        return T.ITEMS_RU if self.painter.cyrillic else T.ITEMS_EN

    # -- растеризация -------------------------------------------------------
    def compose(self, sel: int):
        lay = self.lay
        render.draw(self.buf, lay, sel)
        try:
            surf = self.pygame.image.frombytes(self.buf, (lay.width, lay.height), "RGBA")
        except TypeError:
            surf = self.pygame.image.frombytes(bytes(self.buf), (lay.width, lay.height), "RGBA")
        surf = surf.convert()
        self.paint(surf, lay, sel)
        return surf

    def paint(self, surf, lay: L.Layout, sel: int) -> None:
        painter = self.painter
        line_title = lay.title_px * 13 // 10
        sub = T.SUBTITLE_RU if painter.cyrillic else T.SUBTITLE_EN
        hint = T.HINT_RU if painter.cyrillic else T.HINT_EN

        # шапка: марку рисует C, здесь только текст
        tracking = max(1, lay.height * T.TRACKING_PM // 1000)
        word = painter.tracked(T.WORDMARK, lay.title_px, T.ACCENT, tracking)
        surf.blit(word, (lay.word_x, lay.word_y + (line_title - word.get_height()) // 2))

        sub_s = painter.text(sub, lay.small_px, T.TEXT_DIM)
        surf.blit(sub_s, (lay.sub_x, lay.sub_y))

        # надпись секции над меню
        section = T.SECTION_RU if painter.cyrillic else T.SECTION_EN
        section_s = painter.tracked(section, lay.small_px, T.TEXT_DIM,
                                    max(1, lay.small_px // 3))
        surf.blit(section_s, (lay.item_text_x,
                              lay.item_y0 - section_s.get_height() - lay.small_px))

        # меню: подпись + номер пункта справа
        right = lay.item_x + lay.item_w - max(6, lay.pad_x // 2)
        for index, label in enumerate(self.labels()):
            color = T.ACCENT if index == sel else T.TEXT
            text = painter.text(label, lay.body_px, color)
            top = L.item_text_y(lay, index, text.get_height())
            surf.blit(text, (lay.item_text_x, top))

            number = painter.text(f"{index + 1:02d}", lay.small_px, T.TEXT_DIM)
            surf.blit(number, (right - number.get_width(),
                               top + (text.get_height() - number.get_height()) // 2))

        # подвал: подсказка слева, версия справа
        hint_s = painter.text(hint, lay.small_px, T.TEXT_DIM)
        surf.blit(hint_s, (lay.footer_x, lay.footer_text_y))
        version = painter.text(T.VERSION, lay.small_px, T.TEXT_DIM)
        surf.blit(version, (right - version.get_width(), lay.footer_text_y))

    def frame(self, sel: int):
        surf = self._frames.get(sel)
        if surf is None:
            surf = self.compose(sel)
            if len(self._frames) > 2 * T.MENU_COUNT:  # кеш ограничен и не растёт
                self._frames.clear()
            self._frames[sel] = surf
        return surf

    # -- события ------------------------------------------------------------
    def hit(self, pos) -> int:
        x, y = pos
        lay = self.lay
        if x < lay.item_x or x >= lay.item_x + lay.item_w:
            return -1
        for index in range(T.MENU_COUNT):
            top = L.item_y(lay, index)
            if top <= y < top + lay.item_h:
                return index
        return -1

    def select(self, index: int) -> None:
        if index >= 0 and index != self.sel:
            self.sel = index
            self.dirty = True

    def activate(self, index: int) -> None:
        label = self.labels()[index]
        if index == T.MENU_COUNT - 1:  # «Выход»
            self.running = False
        else:
            print(f"меню -> {label}")

    def save(self, path: str) -> None:
        directory = os.path.dirname(os.path.abspath(path))
        os.makedirs(directory, exist_ok=True)
        self.pygame.image.save(self.screen, path)
        width, height = self.screen.get_size()
        print(f"скриншот сохранён: {path} ({width}x{height})")

    def toggle_fullscreen(self) -> None:
        try:
            if self.pygame.display.toggle_fullscreen() != 0:
                raise self.pygame.error("драйвер отказал")
        except Exception:
            # Ручная пересборка режима — надёжнее на некоторых WM.
            self.fullscreen = not self.fullscreen
            self.screen = create_screen(self.pygame, self.args, self.fullscreen)
        else:
            self.fullscreen = not self.fullscreen
        self.rebuild()

    def handle(self, event) -> None:
        pygame = self.pygame
        if event.type == pygame.QUIT:
            self.running = False
        elif event.type == pygame.MOUSEMOTION:
            self.select(self.hit(event.pos))
        elif event.type == pygame.MOUSEBUTTONDOWN and event.button == 1:
            index = self.hit(event.pos)
            if index >= 0:
                self.select(index)
                self.activate(index)
        elif event.type == pygame.KEYDOWN:
            self.on_key(event.key)

    def on_key(self, key: int) -> None:
        pygame = self.pygame
        if key in (pygame.K_ESCAPE, pygame.K_q):
            self.running = False
        elif key in (pygame.K_DOWN, pygame.K_s):
            self.select((self.sel + 1) % T.MENU_COUNT)
        elif key in (pygame.K_UP, pygame.K_w):
            self.select((self.sel - 1) % T.MENU_COUNT)
        elif key in (pygame.K_RETURN, pygame.K_KP_ENTER, pygame.K_SPACE):
            self.activate(self.sel)
        elif key == pygame.K_F2:
            self.save(self.args.screenshot or "screenshots/shot.png")
        elif key == pygame.K_F11:
            self.toggle_fullscreen()

    # -- главный цикл -------------------------------------------------------
    def run(self) -> None:
        started = time.monotonic()
        fps = max(1, self.args.fps)

        while self.running:
            for event in self.pygame.event.get():
                self.handle(event)

            # Кадр перерисовывается только при изменении состояния:
            # в покое — один pump событий и больше ничего.
            if self.dirty:
                self.screen.blit(self.frame(self.sel), (0, 0))
                self.pygame.display.flip()
                self.dirty = False
                self.presented += 1
                if self.args.screenshot and self.presented == 1:
                    self.save(self.args.screenshot)
                    break

            self.frames += 1
            if self.args.frames and self.frames >= self.args.frames:
                break
            if self.args.duration and time.monotonic() - started >= self.args.duration:
                break

            self.clock.tick(fps)

        self.pygame.quit()


def main(argv: list[str] | None = None) -> int:
    args = build_parser().parse_args(argv)

    if args.bench:
        import bench

        return bench.run()

    if args.print_backend:
        render.use(args.backend)
        print(render.status())
        return 0

    render.use(args.backend)
    headless_fallback()

    try:
        import pygame  # noqa: F401
    except ImportError:
        print("не найден pygame. Установите зависимости:\n"
              "    python -m pip install -r requirements.txt", file=sys.stderr)
        return 1

    app = App(args)
    code = app.open_display()
    if code:
        return code
    try:
        app.run()
    except KeyboardInterrupt:
        pass
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
