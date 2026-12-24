# EMPTY

Минимальная игра на Python + C: **фуллскрин**, **монохром**, слева — **сайдбар ровно 33.3% ширины** и 100% высоты, справа — чистая чёрная игровая зона.

![Скриншот](screenshots/000.png)

Всё, что можно было вынести из Python, вынесено в C: **весь кадр растеризует C-ядро** (`native/render.c`) одним вызовом, Python занимается только окном, событиями и кешем кадров.

## Почему это быстро

| Приём | Что даёт |
| --- | --- |
| C-ядро `native/render.c` | кадр 1920x1080 — **0.42 мс** (~4.9 Гпикс/с, ~2400 кадров/с) |
| Ноль аллокаций в горячем пути | один буфер на процесс, один вызов C на кадр |
| Кеш кадров по состоянию | при смене пункта меню перерисовка **не выполняется вообще** — берётся готовый кадр |
| Перерисовка только при изменении | в покое цикл = pump событий + `clock.tick`: **~0% CPU**, ни одного `fill`/`blit`/`flip` |
| Целочисленная сетка (промилле) | один и тот же кадр побайтно на любом разрешении и машине |
| Три бэкенда с проверкой паритета | `cython` → `c` (ctypes) → `python`, все дают **одинаковые байты** (`parity.py`) |
| 4K без просадки логики | 3840x2160 — 3.4 мс/кадр (память ограничивает, а не код) |

Замер на этой машине (`python bench.py`):

```
native (cython):    0.420 мс/кадр     4933.3 Мпикс/с       2379 кадров/с
python (эталон):    1.062 мс/кадр     1952.7 Мпикс/с        942 кадров/с
       ускорение:      2.5x
```

## Установка и запуск (Linux)

```bash
python3 -m venv .venv && source .venv/bin/activate
pip install -r requirements.txt

make -C native          # собирает build/native/libblackrender.so (gcc -O3)
python main.py          # фуллскрин, сайдбар 33.3% слева
```

Без `make` приложение тоже работает — на эталонном Python-бэкенде
(`--backend python`), просто медленнее.

Cython-ускоритель (необязательный, тот же C, но без ctypes):

```bash
pip install cython
python setup.py build_ext --inplace     # нужны заголовки Python (python3-dev)
```

### Флаги

```bash
python main.py --windowed                      # окно вместо фуллскрина
python main.py --size 1920x1080                # конкретное разрешение
python main.py --screenshot screenshots/000.png
python main.py --backend python                # форсировать Python-эталон
python main.py --print-backend                 # какой бэкенд активен
python main.py --bench                         # замер C против Python
python main.py --frames 3 --duration 2         # для тестов/CI
python main.py --version
```

### Управление

| Клавиши | Действие |
| --- | --- |
| мышь / `↑` `↓` / `W` `S` | выбор пункта меню |
| `Enter` / `Space` | активировать пункт (`Выход` — выход) |
| `ESC` / `Q` | выход |
| `F2` | сохранить скриншот |
| `F11` | переключить фуллскрин/окно |

## Структура

| Файл | Назначение |
| --- | --- |
| `main.py` | рантайм: окно, фуллскрин, события, кеш кадров, текст |
| `theme.py` | палитра (строго серые), сетка в промилле, тексты |
| `layout.py` | геометрия кадра — единственный источник истины для C и Python |
| `render.py` | выбор бэкенда: Cython → C (ctypes) → Python |
| `render_py.py` | эталонный Python-растеризатор (тот же кадр побайтно) |
| `native/render.c`, `native/render.h` | C-ядро: весь кадр, ноль зависимостей |
| `native/blackengine.pyx` | Cython-обёртка над тем же C-ядром |
| `native/selftest.c` | проверка C без Python + микро-бенчмарк |
| `native/Makefile` | `gcc -O3 -funroll-loops -ftree-vectorize` |
| `bench.py`, `parity.py` | замер скорости и побайтовая сверка бэкендов |
| `tools/check_screenshot.py` | проверка скриншота: монохром, 33.3%, чёрная зона, пробы геометрии |
| `.github/workflows/build.yml` | CI: C-сборка → паритет → бенч → пакет → скриншот → пуш PNG |

### Поток кадра

```
layout.measure(w, h)  →  geom (19 целых чисел)
                          ↓
   render.draw(buf, lay, sel)  →  C: br_draw()  →  RGBA-буфер
                          ↓
   pygame.image.frombytes → текст (кеш поверхностей) → кеш кадра по sel
                          ↓
   screen.blit(кадр) + display.flip()   ← только когда состояние изменилось
```

## CI

`.github/workflows/build.yml` (push / PR / вручную):

1. `make -C native all selftest` — сборка C-ядра и его самопроверка;
2. `python setup.py build_ext --inplace` — Cython-ускоритель (шаг необязательный);
3. `python parity.py` — C, Cython и Python обязаны нарисовать **одни и те же байты**;
4. `python bench.py` — цифры производительности в логе;
5. `python -m build` — wheel + sdist, артефакт `dist`;
6. Xvfb 1920x1080 → запуск в фуллскрине с `--require-fullscreen`;
7. `tools/check_screenshot.py` — монохром, сайдбар 33.3%, чёрная игровая зона, пробы;
8. коммит и пуш `screenshots/000.png` от `github-actions[bot]` (`GITHUB_TOKEN`, без секретов).

Пуши от `GITHUB_TOKEN` не запускают воркфлоу заново, плюс `screenshots/**` в `paths-ignore` — цикла нет.

## Лицензия

MIT — делайте что хотите.
