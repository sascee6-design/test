/*
 * main.c — EMPTY: чистое меню без текста на чистом C + SDL2.
 *
 * Фуллскрин во Full HD (1920x1080): слева панель ровно 33.3% ширины и 100%
 * высоты, справа — чёрная игровая зона. Кадр целиком рисует наш растеризатор;
 * при смене пункта перерисовываются и уезжают в текстуру только два пункта
 * (dirty-rect), а не весь кадр. В покое программа спит в SDL_WaitEventTimeout.
 */
#define _POSIX_C_SOURCE 200809L

#include <SDL.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "layout.h"
#include "png.h"
#include "raster.h"
#include "theme.h"

#define APP_VERSION "4.0.0"
#define APP_TITLE "EMPTY"

/* Full HD — целевое разрешение фуллскрина */
#define FHD_WIDTH 1920
#define FHD_HEIGHT 1080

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
    int selftest;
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
            "EMPTY %s — чистое меню без текста, фуллскрин Full HD (чистый C + SDL2)\n\n"
            "  --windowed               окно вместо фуллскрина\n"
            "  --size WxH               разрешение (по умолчанию %dx%d)\n"
            "  --select N               активный пункт меню (0..%d)\n"
            "  --fps N                  максимум пробуждений в секунду (0 = только события)\n"
            "  --frames N               выйти после N кадров\n"
            "  --duration S             выйти через S секунд\n"
            "  --screenshot PATH        сохранить кадр в PNG и выйти\n"
            "  --require-fullscreen     ошибка, если фуллскрин не включился\n"
            "  --bench [N]              замер: полный кадр и dirty-rect (по умолчанию 500)\n"
            "  --selftest               проверить, что dirty-rect = полный кадр\n"
            "  --print-status           показать окружение и выйти\n"
            "  --version                версия\n",
            APP_VERSION, FHD_WIDTH, FHD_HEIGHT, MENU_COUNT - 1);
}

static int parse_args(options *o, int argc, char **argv)
{
    int i;

    o->windowed = 0;
    o->want_width = FHD_WIDTH;
    o->want_height = FHD_HEIGHT;
    o->fps = 0;
    o->frames = 0;
    o->duration = 0.0;
    o->screenshot = NULL;
    o->select = 0;
    o->require_fullscreen = 0;
    o->bench_reps = 0;
    o->print_status = 0;
    o->selftest = 0;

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
            o->bench_reps = 500;
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                o->bench_reps = atoi(argv[++i]);
                if (o->bench_reps <= 0) {
                    o->bench_reps = 500;
                }
            }
        } else if (strcmp(a, "--print-status") == 0) {
            o->print_status = 1;
        } else if (strcmp(a, "--selftest") == 0) {
            o->selftest = 1;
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

/* Заливка в текстуру ровно одного прямоугольника кадра. */
static void app_upload(app *a, rect_t r)
{
    SDL_Rect dst;

    if (a->renderer == NULL || a->texture == NULL) {
        return;
    }
    dst.x = r.x;
    dst.y = r.y;
    dst.w = r.w;
    dst.h = r.h;
    SDL_UpdateTexture(a->texture, &dst,
                      (const uint8_t *)a->fb +
                          ((size_t)r.y * (size_t)a->lay.width + (size_t)r.x) * sizeof(uint32_t),
                      a->lay.width * (int)sizeof(uint32_t));
}

static void app_upload_all(app *a)
{
    if (a->renderer == NULL || a->texture == NULL) {
        return;
    }
    SDL_UpdateTexture(a->texture, NULL, a->fb, a->lay.width * (int)sizeof(uint32_t));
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
}

/* Полная отрисовка: старт, смена разрешения, скриншот. */
static void app_render_all(app *a)
{
    raster_frame(a->fb, &a->lay, a->sel);
    app_upload_all(a);
    a->dirty = 1;
}

/* Вывод кадра: текстура закрывает всё окно, поэтому RenderClear не нужен. */
static void app_present(app *a)
{
    if (a->renderer == NULL || a->texture == NULL) {
        return;
    }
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

/* Смена пункта: перерисовываются и уезжают в текстуру только два пункта. */
static void app_select(app *a, int index)
{
    const int old = a->sel;

    if (index < 0 || index >= MENU_COUNT || index == old) {
        return;
    }
    a->sel = index;

    app_upload(a, raster_item(a->fb, &a->lay, old, 0));
    app_upload(a, raster_item(a->fb, &a->lay, index, 1));
    a->dirty = 1;
}

/* --- фуллскрин Full HD --------------------------------------------------- */

static void app_fullscreen(app *a, int want_w, int want_h)
{
    SDL_DisplayMode target;
    SDL_DisplayMode closest;

    SDL_zero(target);
    target.w = want_w;
    target.h = want_h;

    /* Пытаемся включить настоящий режим 1920x1080, а не растянутый рабочий стол. */
    if (SDL_GetClosestDisplayMode(0, &target, &closest) != NULL) {
        if (SDL_SetWindowDisplayMode(a->window, &closest) == 0 &&
            SDL_SetWindowFullscreen(a->window, SDL_WINDOW_FULLSCREEN) == 0) {
            printf("фуллскрин: %dx%d@%d Гц\n", closest.w, closest.h, closest.refresh_rate);
            return;
        }
    }
    if (SDL_SetWindowFullscreen(a->window, SDL_WINDOW_FULLSCREEN_DESKTOP) == 0) {
        printf("фуллскрин: рабочий стол (нужный режим недоступен)\n");
        return;
    }
    fprintf(stderr, "фуллскрин не включился: %s\n", SDL_GetError());
}

/* --- самопроверка ------------------------------------------------------- */

/* dirty-rect обязан давать побайтно тот же кадр, что и полная отрисовка. */
static int run_selftest(int width, int height)
{
    layout_t lay;
    uint32_t *ref;
    uint32_t *work;
    const size_t bytes = (size_t)width * (size_t)height * sizeof(uint32_t);
    int from;
    int to;
    int checks = 0;
    int mismatches = 0;

    layout_measure(&lay, width, height);
    ref = (uint32_t *)malloc(bytes);
    work = (uint32_t *)malloc(bytes);
    if (ref == NULL || work == NULL) {
        free(ref);
        free(work);
        return 2;
    }

    for (to = 0; to < MENU_COUNT; ++to) {
        raster_frame(ref, &lay, to);
        for (from = 0; from < MENU_COUNT; ++from) {
            if (from == to) {
                continue;
            }
            raster_frame(work, &lay, from);
            raster_item(work, &lay, from, 0);
            raster_item(work, &lay, to, 1);
            ++checks;
            if (memcmp(work, ref, bytes) != 0) {
                ++mismatches;
                fprintf(stderr, "РАСХОЖДЕНИЕ: из пункта %d в %d\n", from, to);
            }
        }
    }

    free(ref);
    free(work);

    printf("самопроверка dirty-rect: %d переходов, %dx%d\n", checks, width, height);
    if (mismatches > 0) {
        printf("ПРОВАЛ: расхождений %d\n", mismatches);
        return 1;
    }
    printf("OK: dirty-rect даёт побайтно тот же кадр\n");
    return 0;
}

/* --- замер --------------------------------------------------------------- */

static int run_bench(int reps, int width, int height)
{
    layout_t lay;
    uint32_t *fb;
    int i;
    double t0;
    double ms_full;
    double ms_dirty;
    uint64_t checksum = 1469598103934665603ull;
    const double mpx = (double)width * (double)height / 1.0e6;

    layout_measure(&lay, width, height);
    fb = (uint32_t *)malloc((size_t)width * (size_t)height * sizeof(uint32_t));
    if (fb == NULL) {
        return 2;
    }

    raster_frame(fb, &lay, 1);
    t0 = now_ms();
    for (i = 0; i < reps; ++i) {
        raster_frame(fb, &lay, i % MENU_COUNT);
    }
    ms_full = (now_ms() - t0) / (double)reps;

    t0 = now_ms();
    for (i = 0; i < reps; ++i) {
        raster_item(fb, &lay, (i + 1) % MENU_COUNT, 0);
        raster_item(fb, &lay, i % MENU_COUNT, 1);
    }
    ms_dirty = (now_ms() - t0) / (double)reps;

    for (i = 0; i < width * height; ++i) {
        checksum = (checksum ^ fb[i]) * 1099511628211ull;
    }

    printf("кадр: %dx%d (%.2f Мпикс), сайдбар %d px (%.2f%%)\n",
           width, height, mpx, lay.panel_w, lay.panel_w * 100.0 / (double)width);
    printf("полный кадр:        %.3f мс/кадр  %7.1f Мпикс/с  %5.0f кадров/с\n",
           ms_full, mpx / (ms_full / 1000.0), 1000.0 / ms_full);
    printf("dirty (два пункта): %.3f мс/кадр  в %5.1f раза меньше работы\n",
           ms_dirty, ms_full / (ms_dirty > 0.0 ? ms_dirty : 1e-9));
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

    a.window = SDL_CreateWindow(APP_TITLE, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                o->want_width, o->want_height,
                                SDL_WINDOW_ALLOW_HIGHDPI);
    if (a.window == NULL) {
        fprintf(stderr, "окно не создалось: %s\n", SDL_GetError());
        SDL_Quit();
        return 2;
    }

    if (!o->windowed) {
        app_fullscreen(&a, o->want_width, o->want_height);
        if (o->require_fullscreen &&
            (SDL_GetWindowFlags(a.window) & SDL_WINDOW_FULLSCREEN) == 0) {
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

    {
        int w = 0;
        int h = 0;
        SDL_GetWindowSize(a.window, &w, &h);
        if (w <= 0 || h <= 0) {
            w = o->want_width;
            h = o->want_height;
        }
        app_layout(&a, w, h);

        printf("режим: %s %dx%d, сайдбар %d px (%.2f%%), высота панели %d px (100%%)\n",
               (SDL_GetWindowFlags(a.window) & SDL_WINDOW_FULLSCREEN) ? "fullscreen" : "window",
               a.lay.width, a.lay.height,
               a.lay.panel_w, a.lay.panel_w * 100.0 / (double)a.lay.width, a.lay.height);
    }

    app_render_all(&a);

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
                        printf("пункт меню %d\n", a.sel + 1);
                    }
                } else if (key == SDLK_F2) {
                    app_save_png(&a, o->screenshot != NULL ? o->screenshot : "screenshots/shot.png");
                } else if (key == SDLK_F11) {
                    const int on = (SDL_GetWindowFlags(a.window) & SDL_WINDOW_FULLSCREEN) ? 0 : 1;
                    if (on) {
                        app_fullscreen(&a, o->want_width, o->want_height);
                    } else {
                        SDL_SetWindowFullscreen(a.window, 0);
                    }
                    {
                        int w = 0;
                        int h = 0;
                        SDL_GetWindowSize(a.window, &w, &h);
                        if (w > 0 && h > 0) {
                            app_layout(&a, w, h);
                            app_render_all(&a);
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
            } else if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_EXPOSED) {
                a.dirty = 1; /* окно перерисовали снаружи — отдадим кадр заново */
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
    SDL_DisplayMode mode;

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
    if (SDL_GetDesktopDisplayMode(0, &mode) == 0) {
        printf("рабочий стол: %dx%d@%d Гц\n", mode.w, mode.h, mode.refresh_rate);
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
    if (o.selftest) {
        return run_selftest(o.want_width, o.want_height);
    }
    if (o.bench_reps > 0) {
        return run_bench(o.bench_reps, o.want_width, o.want_height);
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
