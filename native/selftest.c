#define _POSIX_C_SOURCE 200809L

/*
 * selftest.c — проверка ядра без Python: корректность пикселей + замер скорости.
 * Сборка: make -C native selftest
 */
#include "render.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static double now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1.0e6;
}

int main(int argc, char **argv)
{
    const int32_t w = argc > 1 ? atoi(argv[1]) : 1920;
    const int32_t h = argc > 2 ? atoi(argv[2]) : 1080;
    const int32_t reps = argc > 3 ? atoi(argv[3]) : 200;

    if (w <= 0 || h <= 0) {
        fprintf(stderr, "плохой размер\n");
        return 2;
    }

    uint8_t *buf = (uint8_t *)malloc((size_t)w * (size_t)h * 4u);
    if (buf == NULL) {
        fprintf(stderr, "нет памяти\n");
        return 2;
    }

    br_geom g;
    memset(&g, 0, sizeof g);
    g.width = w;
    g.height = h;
    g.panel_w = (int32_t)((int64_t)w * 333 / 1000);
    g.item_x = g.panel_w / 10;
    g.item_w = g.panel_w - 2 * g.item_x;
    g.item_h = h * 42 / 1000;
    g.item_y0 = h * 380 / 1000;
    g.item_step = g.item_h + h * 12 / 1000;
    g.sel = 1;
    g.mark_x = g.panel_w / 10;
    g.mark_y = h * 92 / 1000;
    g.mark_size = h * 20 / 1000;
    g.rule_header_y = h * 200 / 1000;
    g.rule_footer_y = h * 928 / 1000;
    g.c_panel = 0x0E0E0E;
    g.c_sel = 0x1C1C1C;
    g.c_border = 0x2A2A2A;
    g.c_accent = 0xF2F2F2;
    g.c_game = 0x000000;

    /* Прогрев и замер. */
    br_draw(buf, &g);
    const double t0 = now_ms();
    for (int32_t i = 0; i < reps; ++i) br_draw(buf, &g);
    const double dt = now_ms() - t0;

    const uint32_t *px = (const uint32_t *)buf;
    const uint32_t game = px[(size_t)(h - 1) * (size_t)w + (size_t)(w - 1)];
    const uint32_t panel_top = px[0];
    const double ms_per_frame = reps > 0 ? dt / (double)reps : 0.0;
    const double mpx = (double)w * (double)h / 1.0e6;
    const double mpx_s = ms_per_frame > 0.0 ? mpx / (ms_per_frame / 1000.0) : 0.0;

    printf("ядро: %s\n", br_version());
    printf("кадр: %dx%d (%.2f Мпикс), сайдбар: %d px (%.1f%% ширины)\n",
           w, h, mpx, g.panel_w, 100.0 * (double)g.panel_w / (double)w);
    printf("игровая зона: 0x%08X (ожидалось 0xFF000000)\n", game);
    printf("панель:       0x%08X\n", panel_top);
    printf("%d кадров: %.3f мс/кадр, %.1f Мпикс/с\n", reps, ms_per_frame, mpx_s);

    const int ok = (game == 0xFF000000u) && (panel_top != game);
    free(buf);

    if (!ok) {
        fprintf(stderr, "ПРОВАЛ: пиксели не те\n");
        return 1;
    }

    printf("OK\n");
    return 0;
}
