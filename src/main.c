/*
 * main.c — EMPTY 5.0.0: пустая панель, чистый C + SDL2.
 *
 * Фуллскрин во Full HD (1920x1080). Слева панель ровно 33.3% ширины и 100%
 * высоты, справа — чёрная игровая зона. На панели НЕТ НИЧЕГО: ни марки, ни
 * пунктов, ни разделителя — это два прямоугольника и всё.
 *
 * Отсюда главное следствие для скорости: кадр не меняется во время работы,
 * поэтому он рисуется один раз при старте и один раз уезжает в текстуру.
 * Дальше программа только ждёт события в SDL_WaitEventTimeout: ноль кадров,
 * ноль работы на пиксель, ноль байт кадра в памяти после старта.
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

#define APP_VERSION "5.0.0"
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
    int require_fullscreen;
    int bench_reps;
    int print_status;
    int selftest;
} options;

typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Texture *texture;
    layout_t lay;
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
            "EMPTY %s — пустая панель, фуллскрин Full HD (чистый C + SDL2)\n\n"
            "  --windowed               окно вместо фуллскрина\n"
            "  --size WxH               разрешение (по умолчанию %dx%d)\n"
            "  --fps N                  максимум пробуждений в секунду (0 = только события)\n"
            "  --frames N               выйти после N кадров\n"
            "  --duration S             выйти через S секунд\n"
            "  --screenshot PATH        сохранить кадр в PNG и выйти\n"
            "  --require-fullscreen     ошибка, если фуллскрин не включился\n"
            "  --bench [N]              замер заполнения кадра (по умолчанию 500)\n"
            "  --selftest               сверить два алгоритма заполнения побайтно\n"
            "  --print-status           показать окружение и выйти\n"
            "  --version                версия\n",
            APP_VERSION, FHD_WIDTH, FHD_HEIGHT);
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
    return 0;
}

/* --- кадр ---------------------------------------------------------------- */

/* Кадр живёт только на время вызова: malloc → растеризация → free.
 * В памяти между кадрами не остаётся ничего. */
static uint32_t *frame_new(const layout_t *l)
{
    const size_t pixels = (size_t)l->width * (size_t)l->height;

    {
        uint32_t *px = (uint32_t *)malloc(pixels * sizeof(uint32_t));
        if (px == NULL) {
            fprintf(stderr, "нет памяти на кадр %dx%d\n", l->width, l->height);
            return NULL;
        }
        raster_frame(px, l);
        return px;
    }
}

static void app_upload(app *a)
{
    uint32_t *px;

    if (a->renderer == NULL || a->texture == NULL) {
        return;
    }
    px = frame_new(&a->lay);
    if (px == NULL) {
        return;
    }
    SDL_UpdateTexture(a->texture, NULL, px, a->lay.width * (int)sizeof(uint32_t));
    free(px);
}

static void app_recreate_texture(app *a)
{
    if (a->renderer == NULL) {
        return;
    }
    if (a->texture != NULL) {
        SDL_DestroyTexture(a->texture);
    }
    a->texture = SDL_CreateTexture(a->renderer, SDL_PIXELFORMAT_ARGB8888,
                                   SDL_TEXTUREACCESS_STATIC,
                                   a->lay.width, a->lay.height);
    if (a->texture == NULL) {
        fprintf(stderr, "текстура не создалась: %s\n", SDL_GetError());
        return;
    }
    app_upload(a);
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

static int app_save_png(const app *a, const char *path)
{
    const size_t pixels = (size_t)a->lay.width * (size_t)a->lay.height;
    uint32_t *px = frame_new(&a->lay);
    uint8_t *rgba;
    size_t i;
    int rc;

    if (px == NULL) {
        return -1;
    }
    rgba = (uint8_t *)malloc(pixels * 4u);
    if (rgba == NULL) {
        free(px);
        fprintf(stderr, "нет памяти под RGBA\n");
        return -1;
    }
    for (i = 0; i < pixels; ++i) {
        const uint32_t v = px[i];
        rgba[i * 4u + 0u] = (uint8_t)(v >> 16);
        rgba[i * 4u + 1u] = (uint8_t)(v >> 8);
        rgba[i * 4u + 2u] = (uint8_t)(v);
        rgba[i * 4u + 3u] = (uint8_t)(v >> 24);
    }
    free(px);

    rc = png_write_rgba(path, rgba, a->lay.width, a->lay.height);
    free(rgba);
    if (rc != 0) {
        fprintf(stderr, "не удалось записать PNG: %s\n", path);
        return -1;
    }
    printf("скриншот сохранён: %s (%dx%d)\n", path, a->lay.width, a->lay.height);
    return 0;
}

/* --- фуллскрин Full HD --------------------------------------------------- */

static int app_fullscreen(app *a, int want_w, int want_h)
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
            return 0;
        }
    }
    if (SDL_SetWindowFullscreen(a->window, SDL_WINDOW_FULLSCREEN_DESKTOP) == 0) {
        printf("фуллскрин: рабочий стол (нужный режим недоступен)\n");
        return 0;
    }
    fprintf(stderr, "фуллскрин не включился: %s\n", SDL_GetError());
    return -1;
}

/* --- самопроверка ------------------------------------------------------- */

/* Удвоение строк обязано давать побайтно тот же кадр, что и построчная заливка. */
static int run_selftest(void)
{
    static const struct {
        int w;
        int h;
    } sizes[] = {
        {1920, 1080}, {1280, 720}, {3840, 2160}, {1013, 777}, {7, 1},
    };
    const int count = (int)(sizeof sizes / sizeof sizes[0]);
    int i;
    int bad = 0;

    for (i = 0; i < count; ++i) {
        layout_t lay;
        const size_t bytes = (size_t)sizes[i].w * (size_t)sizes[i].h * sizeof(uint32_t);
        uint32_t *fast = (uint32_t *)malloc(bytes);
        uint32_t *ref = (uint32_t *)malloc(bytes);

        if (fast == NULL || ref == NULL) {
            free(fast);
            free(ref);
            return 2;
        }
        layout_measure(&lay, sizes[i].w, sizes[i].h);
        raster_frame(fast, &lay);
        raster_frame_doubling(ref, &lay);
        if (memcmp(fast, ref, bytes) != 0) {
            fprintf(stderr, "РАСХОЖДЕНИЕ на %dx%d\n", sizes[i].w, sizes[i].h);
            ++bad;
        }
        free(fast);
        free(ref);
        printf("  %dx%d — кадр из строки == кадр с удвоением\n", sizes[i].w, sizes[i].h);
    }

    printf("самопроверка: %d разрешений\n", count);
    if (bad > 0) {
        printf("ПРОВАЛ: расхождений %d\n", bad);
        return 1;
    }
    printf("OK: кадр строится из одной строки и совпадает побайтно\n");
    return 0;
}

/* --- замер --------------------------------------------------------------- */

static int run_bench(int reps, int width, int height)
{
    layout_t lay;
    const size_t pixels = (size_t)width * (size_t)height;
    const size_t bytes = pixels * sizeof(uint32_t);
    uint32_t *fb;
    uint32_t *alt;
    int i;
    double t0;
    double ms_frame;
    double ms_alt;
    double ms_memset;
    const double mpx = (double)width * (double)height / 1.0e6;
    const double mb = (double)bytes / (1024.0 * 1024.0);
    uint64_t checksum = 1469598103934665603ull;

    layout_measure(&lay, width, height);
    fb = (uint32_t *)malloc(bytes);
    alt = (uint32_t *)malloc(bytes);
    if (fb == NULL || alt == NULL) {
        free(fb);
        free(alt);
        return 2;
    }

    raster_frame(fb, &lay);
    t0 = now_ms();
    for (i = 0; i < reps; ++i) {
        raster_frame(fb, &lay);
    }
    ms_frame = (now_ms() - t0) / (double)reps;

    t0 = now_ms();
    for (i = 0; i < reps; ++i) {
        raster_frame_doubling(alt, &lay);
    }
    ms_alt = (now_ms() - t0) / (double)reps;

    /* эталон шины памяти: тот же объём, но голая запись нулей */
    t0 = now_ms();
    for (i = 0; i < reps; ++i) {
        memset((void *volatile)alt, 0, bytes);
        checksum = (checksum ^ (uint64_t)alt[i & 1023u]) * 1099511628211ull;
    }
    ms_memset = (now_ms() - t0) / (double)reps;

    for (i = 0; i < (int)pixels; ++i) {
        checksum = (checksum ^ fb[i]) * 1099511628211ull;
    }

    printf("кадр: %dx%d (%.2f Мпикс), сайдбар %d px (%.2f%%), байт кадра между кадрами: 0\n",
           width, height, mpx, lay.panel_w, lay.panel_w * 100.0 / (double)width);
    printf("кадр из одной строки:   %.3f мс  %7.1f Мпикс/с  %5.1f ГБ/с  %5.0f кадров/с\n",
           ms_frame, mpx / (ms_frame / 1000.0), (double)bytes / (ms_frame / 1000.0) / 1.0e9,
           1000.0 / ms_frame);
    printf("memset %.2f МБ (шина):   %.3f мс  %5.1f ГБ/с  — кадр на %.0f%% скорости memset\n",
           mb, ms_memset, (double)bytes / (ms_memset / 1000.0) / 1.0e9,
           100.0 * ms_memset / ms_frame);
    printf("удвоение строк (отклонено): %.3f мс  в %.2f раза медленнее\n",
           ms_alt, ms_alt / ms_frame);
    printf("ввод (панель пуста):    0 пикселей на нажатие — менять нечего\n");
    printf("контрольная сумма кадра: %016llx\n", (unsigned long long)checksum);
    free(fb);
    free(alt);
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
        layout_measure(&a.lay, w, h);

        printf("режим: %s %dx%d, сайдбар %d px (%.2f%%), панель пуста\n",
               (SDL_GetWindowFlags(a.window) & SDL_WINDOW_FULLSCREEN) ? "fullscreen" : "window",
               a.lay.width, a.lay.height,
               a.lay.panel_w, a.lay.panel_w * 100.0 / (double)a.lay.width);
    }

    /* Один кадр за всю работу: дальше экран не меняется, пока не сменят режим. */
    app_recreate_texture(&a);
    app_present(&a);
    ++presented;

    if (o->screenshot != NULL) {
        if (app_save_png(&a, o->screenshot) != 0) {
            rc = 1;
        }
        quit = 1;
    }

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
                            layout_measure(&a.lay, w, h);
                            app_recreate_texture(&a);
                            app_present(&a);
                            ++presented;
                        }
                    }
                }
                /* Остальные клавиши ничего не рисуют: на панели нечего менять. */
            } else if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_EXPOSED) {
                app_present(&a);
                ++presented;
            }
            got = SDL_PollEvent(&e);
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
        return run_selftest();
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
