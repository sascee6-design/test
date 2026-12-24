/*
 * verify.c — независимая проверка скриншота: читает PNG, а не память процесса.
 *
 *   verify screenshots/000.png 1920x1080
 *
 * Проверяет по всем пикселям кадра, а не по пробам:
 *   1. размер PNG совпадает с ожидаемым;
 *   2. палитра — ровно два оттенка: чёрный (игровая зона) и серый (панель);
 *   3. каждый пиксель равен тому, что предписывает layout_measure():
 *      слева панель, справа чёрный. Значит, на панели НЕТ НИЧЕГО —
 *      ни марки, ни пунктов, ни разделителя;
 *   4. ширина сайдбара — ровно 33.3% (SIDEBAR_NUM/SIDEBAR_DEN);
 *   5. кадр строго монохромный (R == G == B) и непрозрачный.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "layout.h"
#include "png.h"
#include "theme.h"

static int g_problems = 0;

/* Палитра кадра: только эти два оттенка, и ничего больше. */
static int palette_ok(const unsigned char *seen)
{
    static const unsigned char allowed[] = {
        (unsigned char)(C_GAME & 0xFFu),
        (unsigned char)(C_PANEL & 0xFFu),
    };
    int i;
    int j;
    int count = 0;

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
            fprintf(stderr, "ОШИБКА: лишний оттенок серого %d (0x%02X%02X%02X)\n",
                    i, i, i, i);
            ++g_problems;
            return 0;
        }
        ++count;
    }

    printf("  палитра: %d оттенка (0x%02X — панель, 0x%02X — игровая зона)\n",
           count, (unsigned)(C_PANEL & 0xFFu), (unsigned)(C_GAME & 0xFFu));
    if (count != 2) {
        fprintf(stderr, "ОШИБКА: ожидалось ровно два оттенка, найдено %d\n", count);
        ++g_problems;
        return 0;
    }
    return 1;
}

int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : "screenshots/000.png";
    int want_w = 1920;
    int want_h = 1080;
    unsigned char *rgba = NULL;
    int width = 0;
    int height = 0;
    layout_t lay;
    unsigned char seen[256];
    size_t bad = 0;
    size_t i;

    if (argc > 3) {
        if (sscanf(argv[2], "%dx%d", &want_w, &want_h) != 2) {
            fprintf(stderr, "ОШИБКА: размер задаётся как WxH\n");
            return 2;
        }
    }

    if (png_read_rgba(path, &rgba, &width, &height) != 0) {
        fprintf(stderr, "ОШИБКА: не удалось прочитать PNG: %s\n", path);
        return 2;
    }

    printf("файл: %s\n", path);
    printf("  размер: %dx%d\n", width, height);
    if (width != want_w || height != want_h) {
        fprintf(stderr, "ОШИБКА: ожидался размер %dx%d\n", want_w, want_h);
        ++g_problems;
    }

    layout_measure(&lay, width, height);
    printf("  сайдбар: %d px = %.2f%% ширины (нужно 33.3%%)\n",
           lay.panel_w, lay.panel_w * 100.0 / (double)width);
    {
        const int expect = (int)((long long)width * SIDEBAR_NUM / SIDEBAR_DEN);
        if (lay.panel_w != expect) {
            fprintf(stderr, "ОШИБКА: ширина сайдбара %d вместо %d\n", lay.panel_w, expect);
            ++g_problems;
        }
        if (lay.panel_w * 1000 < width * SIDEBAR_NUM - 1000 ||
            lay.panel_w * 1000 > width * SIDEBAR_NUM + 1000) {
            fprintf(stderr, "ОШИБКА: сайдбар не 33.3%% ширины\n");
            ++g_problems;
        }
    }

    memset(seen, 0, sizeof seen);

    /* Главная проверка: каждый пиксель кадра обязан совпасть с ожидаемым.
     * Панель пуста, поэтому ожидать больше нечего. */
    for (i = 0; i < (size_t)width * (size_t)height; ++i) {
        const int x = (int)(i % (size_t)width);
        const unsigned char *p = rgba + i * 4u;
        const uint32_t want = (x < lay.panel_w ? C_PANEL : C_GAME) & 0x00FFFFFFu;
        const uint32_t got = ((uint32_t)p[0] << 16) | ((uint32_t)p[1] << 8) | (uint32_t)p[2];

        if (p[0] != p[1] || p[1] != p[2]) {
            if (bad < 3) {
                fprintf(stderr, "ОШИБКА: не монохром в (%d,%d): %02X%02X%02X\n",
                        x, (int)(i / (size_t)width), p[0], p[1], p[2]);
            }
            ++bad;
            continue;
        }
        if (p[3] != 0xFFu) {
            if (bad < 3) {
                fprintf(stderr, "ОШИБКА: прозрачный пиксель в (%d,%d)\n",
                        x, (int)(i / (size_t)width));
            }
            ++bad;
            continue;
        }
        if (got != want) {
            if (bad < 3) {
                fprintf(stderr, "ОШИБКА: лишний пиксель в (%d,%d): %06X вместо %06X\n",
                        x, (int)(i / (size_t)width), (unsigned)got, (unsigned)want);
            }
            ++bad;
            continue;
        }
        seen[p[0]] = 1;
    }

    if (bad > 0) {
        fprintf(stderr, "ОШИБКА: несовпадений %zu из %zu пикселей\n",
                bad, (size_t)width * (size_t)height);
        ++g_problems;
    } else {
        printf("  пикселей проверено: %zu — все совпали с ожидаемым кадром\n",
               (size_t)width * (size_t)height);
    }

    palette_ok(seen);
    free(rgba);

    if (g_problems != 0) {
        fprintf(stderr, "ПРОВАЛ: проблем %d\n", g_problems);
        return 1;
    }
    printf("OK: панель пуста, ровно два оттенка, сайдбар 33.3%%, зона чёрная\n");
    return 0;
}
