/*
 * main.c — EMPTY: минимальная монохромная игра на чистом C + SDL2.
 *
 * Слева сайдбар ровно на 33.3% ширины и 100% высоты, справа — чёрная игровая
 * зона. Кадр целиком рисует наш растеризатор (raster.c) в свой буфер, дальше
 * одна загрузка текстуры и один RenderCopy. В покое программа спит в
 * SDL_WaitEventTimeout — ни одного кадра, ни одного процента CPU.
 */
#define _POSIX_C_SOURCE 200809L

#include <SDL.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "font.h"
#include "layout.h"
#include "png.h"
#include "raster.h"
#include "theme.h"

#define APP_VERSION "2.0.0"
#define APP_TITLE "EMPTY"

typedef struct {
    int windowed;
    int want_width;
    int want_height;
    int fps;
    long frames;
    double duration;
    const char *screenshot;
    int select;
    int require_fullscreen;
    int bench_reps;
    int print_status;
} options;

typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Texture *texture;
    uint32_t *fb;      /* кадр: width*height слов 0xAARRGGBB */
    uint8_t *rgba;     /* тот же кадр байтами для PNG */
    layout_t lay;
    int sel;
    int dirty;
} app;

static double now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1.0e6;
}

static int parse_size(const char *text, int *width, int *height)
{
    int w = 0;
    int h = 0;
    if (sscanf(text, "%dx%d", &w, &h) != 2 || w <= 0 || h <= 0) {
        return -1;
    }
    *width = w;
    *height = h;
    return 0;
}

static void usage(FILE *out)
{
    fprintf(out,
            "EMPTY %s — монохромная пустая игра (чистый C + SDL2)\n\n"
            "  --windowed               окно вместо фуллскрина\n"
            "  --size WxH               размер окна/фуллскрина\n"
            "  --select N               выбранный пункт меню (0..%d)\n"
            "  --fps N                  максимум пробуждений в секунду (0 = только события)\n"
            "  --frames N               выйти после N кадров\n"
            "  --duration S             выйти через S секунд\n"
            "  --screenshot PATH        сохранить кадр в PNG и выйти\n"
            "  --require-fullscreen     ошибка, если фуллскрин не включился\n"
            "  --bench [N]              замер растеризатора (по умолчанию 200 кадров)\n"
            "  --print-status           показать окружение и выйти\n"
            "  --version                версия\n",
            APP_VERSION, MENU_COUNT - 1);
}

static int parse_args(options *o, int argc, char **argv)
{
    int i;

    o->windowed = 0;
    o->want_width = 0;
    o->want_height = 0;
    o->fps = 0;
    o->frames = 0;
    o->duration = 0.0;
    o->screenshot = NULL;
    o->select = 0;
    o->require_fullscreen = 0;
    o->bench_reps = 0;
    o->print_status = 0;

    for (i = 1; i < argc; ++i) {
        const char *a = argv[i];
        if (strcmp(a, "--windowed") == 0) {
            o->windowed = 1;
        } else if (strcmp(a, "--size") == 0 && i + 1 < argc) {
            if (parse_size(argv[++i], &o->want_width, &o->want_height) != 0) {
                fprintf(stderr, "плохой размер: %s\n", argv[i]);
                return -1;
            }
        } else if (strcmp(a, "--fps") == 0 && i + 1 < argc) {
            o->fps = atoi(argv[++i]);
        } else if (strcmp(a, "--frames") == 0 && i + 1 < argc) {
            o->frames = atol(argv[++i]);
        } else if (strcmp(a, "--duration") == 0 && i + 1 < argc) {
            o->duration = atof(argv[++i]);
        } else if (strcmp(a, "--screenshot") == 0 && i + 1 < argc) {
            o->screenshot = argv[++i];
        } else if (strcmp(a, "--select") == 0 && i + 1 < argc) {
            o->select = atoi(argv[++i]);
        } else if (strcmp(a, "--require-fullscreen") == 0) {
            o->require_fullscreen = 1;
        } else if (strcmp(a, "--bench") == 0) {
            o->bench_reps = 200;
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                o->bench_reps = atoi(argv[++i]);
                if (o->bench_reps <= 0) {
                    o->bench_reps = 200;
                }
            }
        } else if (strcmp(a, "--print-status") == 0) {
            o->print_status = 1;
        } else if (strcmp(a, "--version") == 0) {
            printf("EMPTY %s\n", APP_VERSION);
            exit(0);
        } else if (strcmp(a, "--help") == 0 || strcmp(a, "-h") == 0) {
            usage(stdout);
            exit(0);
        } else {
            fprintf(stderr, "неизвестный аргумент: %s\n", a);
            usage(stderr);
            return -1;
        }
    }

    if (o->select < 0) {
        o->select = 0;
    }
    if (o->select >= MENU_COUNT) {
        o->select = MENU_COUNT - 1;
    }
    return 0;
}

/* --- кадр ---------------------------------------------------------------- */

static void fb_to_rgba(const uint32_t *fb, uint8_t *rgba, size_t pixels)
{
    size_t i;
    for (i = 0; i < pixels; ++i) {
        const uint32_t v = fb[i];
        rgba[i * 4u + 0u] = (uint8_t)(v >> 16);   /* R */
        rgba[i * 4u + 1u] = (uint8_t)(v >> 8);    /* G */
        rgba[i * 4u + 2u] = (uint8_t)(v);         /* B */
        rgba[i * 4u + 3u] = (uint8_t)(v >> 24);   /* A */
    }
}

static int app_save_png(app *a, const char *path)
{
    const size_t pixels = (size_t)a->lay.width * (size_t)a->lay.height;
    fb_to_rgba(a->fb, a->rgba, pixels);
    if (png_write_rgba(path, a->rgba, a->lay.width, a->lay.height) != 0) {
        fprintf(stderr, "не удалось записать PNG: %s\n", path);
        return -1;
    }
    printf("скриншот сохранён: %s (%dx%d)\n", path, a->lay.width, a->lay.height);
    return 0;
}

static void app_layout(app *a, int width, int height)
{
    const size_t pixels = (size_t)width * (size_t)height;

    layout_measure(&a->lay, width, height);

    free(a->fb);
    free(a->rgba);
    a->fb = (uint32_t *)malloc(pixels * sizeof(uint32_t));
    a->rgba = (uint8_t *)malloc(pixels * 4u);
    if (a->fb == NULL || a->rgba == NULL) {
        fprintf(stderr, "нет памяти на кадр %dx%d\n", width, height);
        exit(2);
    }

    if (a->renderer != NULL) {
        if (a->texture != NULL) {
            SDL_DestroyTexture(a->texture);
        }
        a->texture = SDL_CreateTexture(a->renderer, SDL_PIXELFORMAT_ARGB8888,
                                       SDL_TEXTUREACCESS_STATIC, width, height);
        if (a->texture == NULL) {
            fprintf(stderr, "текстура не создалась: %s\n", SDL_GetError());
        }
    }
    a->dirty = 1;
}

static void app_render(app *a)
{
    raster_frame(a->fb, &a->lay, a->sel);
    a->dirty = 1;
}

static void app_present(app *a)
{
    if (a->renderer == NULL || a->texture == NULL) {
        return;
    }
    SDL_UpdateTexture(a->texture, NULL, a->fb, a->lay.width * (int)sizeof(uint32_t));
    SDL_SetRenderDrawColor(a->renderer, 0, 0, 0, 255);
    SDL_RenderClear(a->renderer);
    SDL_RenderCopy(a->renderer, a->texture, NULL, NULL);
    SDL_RenderPresent(a->renderer);
}

/* --- меню ---------------------------------------------------------------- */

static int app_hit(const app *a, int x, int y)
{
    const layout_t *l = &a->lay;
    int i;

    if (x < l->item_x || x >= l->item_x + l->item_w) {
        return -1;
    }
    for (i = 0; i < MENU_COUNT; ++i) {
        const int top = layout_item_y(l, i);
        if (y >= top && y < top + l->item_h) {
            return i;
        }
    }
    return -1;
}

static void app_select(app *a, int index)
{
    if (index >= 0 && index < MENU_COUNT && index != a->sel) {
        a->sel = index;
        app_render(a);
    }
}

/* --- замер --------------------------------------------------------------- */

static int run_bench(int reps, int width, int height)
{
    layout_t lay;
    uint32_t *fb;
    size_t i;
    double t0;
    double ms;
    uint64_t checksum = 1469598103934665603ull;
    const double mpx = (double)width * (double)height / 1.0e6;

    layout_measure(&lay, width, height);
    fb = (uint32_t *)malloc((size_t)width * (size_t)height * sizeof(uint32_t));
    if (fb == NULL) {
        return 2;
    }

    raster_frame(fb, &lay, 1);
    t0 = now_ms();
    for (i = 0; i < (size_t)reps; ++i) {
        raster_frame(fb, &lay, (int)(i % MENU_COUNT));
    }
    ms = (now_ms() - t0) / (double)reps;

    for (i = 0; i < (size_t)width * (size_t)height; ++i) {
        checksum = (checksum ^ fb[i]) * 1099511628211ull;
    }

    printf("кадр: %dx%d (%.2f Мпикс), сайдбар %d px (%.2f%%)\n",
           width, height, mpx, lay.panel_w, lay.panel_w * 100.0 / (double)width);
    printf("%d кадров: %.3f мс/кадр, %.1f Мпикс/с, %.0f кадров/с\n",
           reps, ms, mpx / (ms / 1000.0), 1000.0 / ms);
    printf("контрольная сумма кадра: %016llx\n", (unsigned long long)checksum);
    free(fb);
    return 0;
}

/* --- главный цикл -------------------------------------------------------- */

static int run_app(options *o)
{
    app a;
    int quit = 0;
    long frames = 0;
    long presented = 0;
    double started;
    Uint32 timeout = 500u;
    int rc = 0;

    memset(&a, 0, sizeof a);
    a.sel = o->select;

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 2;
    }
    SDL_StartTextInput();

    {
        Uint32 flags = SDL_WINDOW_ALLOW_HIGHDPI;
        int w = o->want_width > 0 ? o->want_width : 1280;
        int h = o->want_height > 0 ? o->want_height : 720;

        if (!o->windowed) {
            flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
        }
        a.window = SDL_CreateWindow(APP_TITLE, SDL_WINDOWPOS_CENTERED,
                                    SDL_WINDOWPOS_CENTERED, w, h, flags);
        if (a.window == NULL) {
            fprintf(stderr, "окно не создалось: %s\n", SDL_GetError());
            SDL_Quit();
            return 2;
        }
        if (!o->windowed && o->require_fullscreen) {
            if ((SDL_GetWindowFlags(a.window) & SDL_WINDOW_FULLSCREEN) == 0) {
                fprintf(stderr, "ОШИБКА: полноэкранный режим не включился\n");
                SDL_DestroyWindow(a.window);
                SDL_Quit();
                return 3;
            }
        }
        a.renderer = SDL_CreateRenderer(a.window, -1, SDL_RENDERER_SOFTWARE);
        if (a.renderer == NULL) {
            fprintf(stderr, "рендерер недоступен (%s) — работаю без вывода на экран\n",
                    SDL_GetError());
        }
    }

    {
        int w = 0;
        int h = 0;
        SDL_GetWindowSize(a.window, &w, &h);
        if (w <= 0 || h <= 0) {
            w = o->want_width > 0 ? o->want_width : 1280;
            h = o->want_height > 0 ? o->want_height : 720;
        }
        app_layout(&a, w, h);
    }

    printf("режим: %s %dx%d, сайдбар %d px (%.2f%%)\n",
           (SDL_GetWindowFlags(a.window) & SDL_WINDOW_FULLSCREEN) ? "fullscreen" : "window",
           a.lay.width, a.lay.height,
           a.lay.panel_w, a.lay.panel_w * 100.0 / (double)a.lay.width);

    app_render(&a);

    if (o->fps > 0) {
        timeout = (Uint32)(1000 / o->fps);
        if (timeout < 1u) {
            timeout = 1u;
        }
    }
    if (o->duration > 0.0 && timeout > 50u) {
        timeout = 50u;
    }

    started = now_ms();

    while (!quit) {
        SDL_Event e;
        int got = SDL_WaitEventTimeout(&e, timeout);

        while (got) {
            if (e.type == SDL_QUIT) {
                quit = 1;
            } else if (e.type == SDL_KEYDOWN) {
                const SDL_Keycode key = e.key.keysym.sym;
                if (key == SDLK_ESCAPE || key == SDLK_q) {
                    quit = 1;
                } else if (key == SDLK_DOWN || key == SDLK_s) {
                    app_select(&a, (a.sel + 1) % MENU_COUNT);
                } else if (key == SDLK_UP || key == SDLK_w) {
                    app_select(&a, (a.sel + MENU_COUNT - 1) % MENU_COUNT);
                } else if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE) {
                    if (a.sel == MENU_COUNT - 1) {
                        quit = 1;
                    } else {
                        printf("меню -> %s\n", MENU_LABELS[a.sel]);
                    }
                } else if (key == SDLK_F2) {
                    app_save_png(&a, o->screenshot != NULL ? o->screenshot : "screenshots/shot.png");
                } else if (key == SDLK_F11) {
                    const int on = (SDL_GetWindowFlags(a.window) & SDL_WINDOW_FULLSCREEN) ? 0 : 1;
                    SDL_SetWindowFullscreen(a.window, on ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
                    {
                        int w = 0;
                        int h = 0;
                        SDL_GetWindowSize(a.window, &w, &h);
                        if (w > 0 && h > 0) {
                            app_layout(&a, w, h);
                            app_render(&a);
                        }
                    }
                }
            } else if (e.type == SDL_MOUSEMOTION) {
                app_select(&a, app_hit(&a, e.motion.x, e.motion.y));
            } else if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
                const int index = app_hit(&a, e.button.x, e.button.y);
                if (index >= 0) {
                    app_select(&a, index);
                    if (index == MENU_COUNT - 1) {
                        quit = 1;
                    }
                }
            }
            got = SDL_PollEvent(&e);
        }

        if (quit) {
            break;
        }

        if (a.dirty) {
            app_present(&a);
            a.dirty = 0;
            ++presented;
            if (o->screenshot != NULL && presented == 1) {
                if (app_save_png(&a, o->screenshot) != 0) {
                    rc = 1;
                }
                break;
            }
        }

        ++frames;
        if (o->frames > 0 && frames >= o->frames) {
            break;
        }
        if (o->duration > 0.0 && (now_ms() - started) / 1000.0 >= o->duration) {
            break;
        }
    }

    SDL_StopTextInput();
    if (a.texture != NULL) {
        SDL_DestroyTexture(a.texture);
    }
    if (a.renderer != NULL) {
        SDL_DestroyRenderer(a.renderer);
    }
    if (a.window != NULL) {
        SDL_DestroyWindow(a.window);
    }
    free(a.fb);
    free(a.rgba);
    SDL_Quit();
    return rc;
}

static int print_status(void)
{
    SDL_version linked;

    SDL_GetVersion(&linked);
    printf("EMPTY %s\n", APP_VERSION);
    printf("SDL: %d.%d.%d\n", linked.major, linked.minor, linked.patch);
    printf("видеодрайвер: %s\n", SDL_GetCurrentVideoDriver() != NULL
                                     ? SDL_GetCurrentVideoDriver()
                                     : "(не инициализирован)");
    printf("видеодрайверы: ");
    {
        int n = SDL_GetNumVideoDrivers();
        int i;
        for (i = 0; i < n; ++i) {
            printf("%s%s", SDL_GetVideoDriver(i), i + 1 < n ? ", " : "\n");
        }
    }
    return 0;
}

int main(int argc, char **argv)
{
    options o;
    int status;

    if (parse_args(&o, argc, argv) != 0) {
        return 2;
    }
    font_init();

    if (o.bench_reps > 0) {
        return run_bench(o.bench_reps,
                         o.want_width > 0 ? o.want_width : 1920,
                         o.want_height > 0 ? o.want_height : 1080);
    }
    if (o.print_status) {
        if (SDL_Init(SDL_INIT_VIDEO) != 0) {
            fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
            return 2;
        }
        status = print_status();
        SDL_Quit();
        return status;
    }

    return run_app(&o);
}
