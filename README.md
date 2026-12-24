# Empty Black Game

Пустая игра на Python: открывается **на весь экран** и показывает **чёрный фон**.
Никакой графики, звука и логики — чистый каркас, на который можно навешивать игру.

## Что внутри

| Файл | Назначение |
| --- | --- |
| `main.py` | Сама игра: полноэкранное окно, чёрный кадр, выход по `ESC` / `Q` |
| `tools/check_screenshot.py` | Проверка, что скриншот существует, нужного размера и полностью чёрный |
| `.github/workflows/build.yml` | Actions: сборка проекта → скриншот фуллскрина → пуш PNG в `screenshots/` |
| `screenshots/000.png` | Скриншот, который обновляет воркфлоу |
| `pyproject.toml` | Метаданные для сборки `wheel` + `sdist` |

## Запуск на Linux

```bash
python3 -m venv .venv
source .venv/bin/activate
pip install -r requirements.txt

python main.py          # фуллскрин, чёрный экран
```

Выход: `ESC` или `Q` (или `Alt+F4`). Курсор в фуллскрине скрыт.

### Полезные флаги

```bash
python main.py --windowed                # окно 1280x720 вместо фуллскрина (отладка)
python main.py --size 1920x1080          # конкретное разрешение фуллскрина/окна
python main.py --fps 30 --duration 5     # выйти через 5 секунд
python main.py --screenshot screenshots/000.png   # сохранить кадр и выйти
python main.py --require-fullscreen      # упасть с ошибкой, если фуллскрин не включился
```

Если игра запущена без дисплея (CI, сервер), она сама включает `SDL_VIDEODRIVER=dummy`,
поэтому `--screenshot` работает и без X11.

## Скриншоты и GitHub Actions

Воркфлоу `.github/workflows/build.yml` запускается на `push`, на `pull_request` и вручную
(`Actions → Build & Screenshot → Run workflow`). Он:

1. ставит Python и зависимости;
2. **собирает проект** — `python -m build` (wheel + sdist), артефакт `dist` прикладывается к запуску;
3. поднимает виртуальный дисплей **Xvfb 1920x1080** и запускает игру в полноэкранном режиме
   с `--require-fullscreen`, то есть **сборка падает, если фуллскрин на Linux не включился**;
4. снимает кадр в `screenshots/000.png` и проверяет, что он ровно `1920x1080` и полностью чёрный;
5. **коммитит и пушит** `screenshots/000.png` обратно в ветку (коммит `chore(screenshots): ...`).

На `pull_request` шаг пуша пропускается (detached HEAD) — там только сборка и проверка.
Пуш идёт от `github-actions[bot]` через `GITHUB_TOKEN`, поэтому не нужны никакие секреты.
Пуши, сделанные `GITHUB_TOKEN`, не запускают воркфлоу заново, плюс `screenshots/**`
исключён из триггеров — бесконечного цикла не будет.

## Локальная сборка

```bash
pip install build
python -m build            # → dist/empty_black_game-0.1.0-py3-none-any.whl
pip install dist/*.whl
empty-game                 # запуск через точку входа
```

## Один бинарник (по желанию)

```bash
pip install pyinstaller
pyinstaller --onefile --noconsole --name empty-game main.py
./dist/empty-game
```
