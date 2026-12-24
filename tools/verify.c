/*
 * verify.c — независимая проверка скриншота: читает PNG, а не память процесса.
 *
 *   verify screenshots/000.png 1920x1080
 *
 * Проверяет: размер, строгий монохром, ширину сайдбара 33.3%, полностью чёрную
 * игровую зону, палитру ровно из шести оттенков (значит, на кадре нет текста и
 * сглаживания — только прямоугольники) и совпадение проб с layout_measure().
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "layout.h"
#include "png.h"
#include "theme.h"

typedef struct {
    const char *name;
    int x;
    int y;
    uint32_t want; /* 0xRRGGBB */
} probe;

static int g_problems = 0;

static void fail(const char *message)
{
    fprintf(stderr, "ОШИБКА: %s\n", message);
    ++g_problems;
}

static uint32_t rgb_at(const uint8_t *rgba, int width, int x, int y)
{
    const uint8_t *p = rgba + ((size_t)y * (size_t)width + (size_t)x) * 4u;
    return ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | (uint32_t)p[2];
}

/* Палитра кадра: ровно эти шесть оттенков, и ничего больше. */
static int palette_ok(const unsigned char *seen)
{
    static const unsigned char allowed[] = {
        (unsigned char)(C_GAME & 0xFFu), (unsigned char)(C_PANEL & 0xFFu),
        (unsigned char)(C_SEL & 0xFFu), (unsigned char)(C_BORDER & 0xFFu),
        (unsigned char)(C_BAR & 0xFFu), (unsigned char)(C_ACCENT & 0xFFu),
    };
    int i;
    int j;

    for (i = 0; i < 256; ++i) {
        int ok = 0;
        if (!seen[i]) {
            continue;
        }
        for (j = 0; j < (int)(sizeof allowed); ++j) {
            if ((unsigned char)allowed[j] == (unsigned char)i) {
                ok = 1;
                break;
            }
        }
        if (!ok) {
            return 0;
        }
    }
    return 1;
}

int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : "screenshots/000.png";
    uint8_t *rgba = NULL;
    int width = 0;
    int height = 0;
    layout_t lay;
    int y;
    int x;
    int monochrome = 1;
    int black_zone = 1;
    unsigned char seen[256];
    int levels = 0;
    probe probes[12];
    int probe_count = 0;
    int i;

    if (png_read_rgba(path, &rgba, &width, &height) != 0) {
        fprintf(stderr, "не удалось прочитать PNG: %s\n", path);
        return 2;
    }

    printf("файл:   %s\nразмер: %dx%d\n", path, width, height);

    if (argc > 2) {
        int ww = 0;
        int hh = 0;
        if (sscanf(argv[2], "%dx%d", &ww, &hh) != 2) {
            fail("не удалось разобрать ожидаемый размер");
        } else if (ww != width || hh != height) {
            fail("размер не совпал с ожидаемым");
        }
    }

    layout_measure(&lay, width, height);
    printf("сайдбар: %d px (%.2f%% ширины), игровая зона: %d px (%.2f%%)\n",
           lay.panel_w, lay.panel_w * 100.0 / (double)width,
           width - lay.panel_w, (width - lay.panel_w) * 100.0 / (double)width);

    if (lay.panel_w != layout_sidebar_width(width)) {
        fail("ширина сайдбара не совпадает с 33.3%");
    }

    memset(seen, 0, sizeof seen);

    for (y = 0; y < height; ++y) {
        const uint8_t *row = rgba + (size_t)y * (size_t)width * 4u;
        for (x = 0; x < width; ++x) {
            const uint8_t *p = row + (size_t)x * 4u;
            const uint32_t value = ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | (uint32_t)p[2];
            if (p[0] != p[1] || p[1] != p[2]) {
                monochrome = 0;
            }
            if (x >= lay.panel_w && value != (C_GAME & 0xFFFFFFu)) {
                black_zone = 0;
            }
            seen[p[0]] = 1;
        }
    }

    for (i = 0; i < 256; ++i) {
        levels += seen[i];
    }

    printf("монохром: %s\n", monochrome ? "да" : "НЕТ");
    printf("игровая зона чёрная: %s\n", black_zone ? "да" : "НЕТ");
    printf("оттенков в кадре: %d (ожидается 6 — только прямоугольники, без текста)\n", levels);

    if (!monochrome) {
        fail("на скриншоте есть цветные пиксели");
    }
    if (!black_zone) {
        fail("в игровой зоне справа есть не чёрные пиксели");
    }
    if (levels != 6) {
        fail("палитра не совпала: лишние оттенки значат текст или сглаживание");
    }
    if (!palette_ok(seen)) {
        fail("в кадре есть оттенок вне палитры темы");
    }

    probes[probe_count++] = (probe){"фон панели", 0, height / 2, C_PANEL & 0xFFFFFFu};
    probes[probe_count++] = (probe){"разделитель", lay.panel_w - 1, height / 2, C_BORDER & 0xFFFFFFu};
    probes[probe_count++] = (probe){"граница зоны", lay.panel_w, height / 2, C_GAME & 0xFFFFFFu};
    probes[probe_count++] = (probe){"марка", lay.mark_x + lay.mark_size / 2,
                                    lay.mark_y + lay.mark_size / 2, C_ACCENT & 0xFFFFFFu};
    probes[probe_count++] = (probe){"подложка пункта", lay.item_x + lay.item_w / 2, lay.item_y0 + 2,
                                    C_SEL & 0xFFFFFFu};
    probes[probe_count++] = (probe){"акцентная полоска", lay.item_x, lay.item_y0 + lay.item_h / 2,
                                    C_ACCENT & 0xFFFFFFu};
    probes[probe_count++] = (probe){"полоса активного", lay.bar_x + 2, lay.item_y0 + lay.item_h / 2,
                                    C_ACCENT & 0xFFFFFFu};
    probes[probe_count++] = (probe){"индикатор активного", lay.dot_x + lay.dot_size / 2,
                                    lay.item_y0 + lay.item_h / 2, C_ACCENT & 0xFFFFFFu};
    probes[probe_count++] = (probe){"полоса второго", lay.bar_x + 2,
                                    lay.item_y0 + lay.item_step + lay.item_h / 2, C_BAR & 0xFFFFFFu};
    probes[probe_count++] = (probe){"фон второго", lay.item_x + lay.item_w / 2,
                                    lay.item_y0 + lay.item_step + 2, C_PANEL & 0xFFFFFFu};
    probes[probe_count++] = (probe){"индикатор второго", lay.dot_x + lay.dot_size / 2,
                                    lay.item_y0 + lay.item_step + lay.item_h / 2, C_BAR & 0xFFFFFFu};

    for (i = 0; i < probe_count; ++i) {
        const uint32_t got = rgb_at(rgba, width, probes[i].x, probes[i].y);
        const int ok = got == probes[i].want;
        printf("  %-20s (%4d,%4d) = 0x%06X%s\n", probes[i].name, probes[i].x, probes[i].y,
               (unsigned)got, ok ? "" : "  ОШИБКА");
        if (!ok) {
            fail(probes[i].name);
        }
    }

    free(rgba);

    printf("\n");
    if (g_problems > 0) {
        printf("ПРОВАЛ: проблем %d\n", g_problems);
        return 1;
    }
    printf("OK: монохром, сайдбар 33.3%%, палитра из 6 оттенков, зона чёрная, меню на месте\n");
    return 0;
}
