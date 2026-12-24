/*
 * raster.c — весь кадр: панель слева, чёрная игровая зона справа.
 * Внутри панели не рисуется ничего — она пуста.
 *
 * Кадр строится из одной строки: 1920 слов пишутся один раз, дальше 1079
 * memcpy по 7.5 КБ вниз. Источник всё время в кэше, приёмник — поток, поэтому
 * получается ~20 ГБ/с — ровно скорость memset, то есть предел шины памяти.
 * Двоичное удвоение строк проверено и отклонено: оно медленнее (см. --bench).
 */
#include "raster.h"

#include <stddef.h>
#include <string.h>

#include "theme.h"

/* Одна строка кадра: панель от x=0 до panel_w, дальше чистый чёрный. */
static void fill_row(uint32_t *restrict row, const layout_t *l)
{
    const size_t panel = (size_t)l->panel_w;
    const size_t total = (size_t)l->width;
    size_t i;

    for (i = 0; i < panel; ++i) {
        row[i] = C_PANEL;
    }
    for (i = panel; i < total; ++i) {
        row[i] = C_GAME;
    }
}

void raster_frame(uint32_t *px, const layout_t *l)
{
    const size_t row_bytes = (size_t)l->width * sizeof(uint32_t);
    const size_t height = (size_t)l->height;
    size_t y;

    if (l->width <= 0 || l->height <= 0) {
        return;
    }

    fill_row(px, l);
    for (y = 1; y < height; ++y) {
        memcpy((unsigned char *)px + y * row_bytes, px, row_bytes);
    }
}

void raster_frame_doubling(uint32_t *px, const layout_t *l)
{
    const size_t row_bytes = (size_t)l->width * sizeof(uint32_t);
    const size_t height = (size_t)l->height;
    size_t rows;

    if (l->width <= 0 || l->height <= 0) {
        return;
    }

    fill_row(px, l);
    rows = 1;
    while (rows < height) {
        size_t n = rows;
        if (n > height - rows) {
            n = height - rows;
        }
        memcpy((unsigned char *)px + rows * row_bytes, px, n * row_bytes);
        rows += n;
    }
}
