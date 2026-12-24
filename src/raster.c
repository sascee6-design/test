/*
 * raster.c — весь кадр: только прямоугольники. Ноль шрифтов, ноль ветвлений
 * в пиксельном цикле, ноль аллокаций.
 */
#include "raster.h"

#include <stddef.h>

#include "theme.h"

static void rect(uint32_t *px, int w, int h,
                 int x, int y, int rw, int rh, uint32_t color)
{
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + rw;
    int y1 = y + rh;
    int yy;

    if (x1 > w) {
        x1 = w;
    }
    if (y1 > h) {
        y1 = h;
    }
    if (x0 >= x1 || y0 >= y1) {
        return;
    }

    {
        const int span = x1 - x0;
        uint32_t *row = px + (size_t)y0 * (size_t)w + (size_t)x0;
        for (yy = y0; yy < y1; ++yy, row += w) {
            int i;
            for (i = 0; i < span; ++i) {
                row[i] = color;
            }
        }
    }
}

/* Пункт меню: подложка + акцентная полоска + полоса + индикатор. */
static void item_draw(uint32_t *px, const layout_t *l, int index, int active)
{
    const int w = l->width;
    const int h = l->height;
    const int y = layout_item_y(l, index);
    const int bar_w = (int)((long long)l->item_w * ITEM_BAR_PM[index] / 1000);
    const int bar_y = y + (l->item_h - l->bar_h) / 2;
    const int dot_y = y + (l->item_h - l->dot_size) / 2;

    if (active) {
        rect(px, w, h, l->item_x, y, l->item_w, l->item_h, C_SEL);
        rect(px, w, h, l->item_x, y, 2, l->item_h, C_ACCENT);
    }
    rect(px, w, h, l->bar_x, bar_y, bar_w, l->bar_h, active ? C_ACCENT : C_BAR);
    rect(px, w, h, l->dot_x, dot_y, l->dot_size, l->dot_size,
         active ? C_ACCENT : C_BAR);
}

rect_t raster_item(uint32_t *px, const layout_t *l, int index, int active)
{
    rect_t r;

    r.x = l->item_x;
    r.y = layout_item_y(l, index);
    r.w = l->item_w;
    r.h = l->item_h;

    /* стираем пункт в цвет панели — только его прямоугольник */
    rect(px, l->width, l->height, r.x, r.y, r.w, r.h, C_PANEL);
    item_draw(px, l, index, active);
    return r;
}

void raster_frame(uint32_t *px, const layout_t *l, int sel)
{
    const int w = l->width;
    const int h = l->height;
    int i;

    /* 1. игровая зона справа — чистый чёрный */
    rect(px, w, h, l->panel_w, 0, w - l->panel_w, h, C_GAME);

    /* 2. панель меню: 33.3% ширины на всю высоту */
    rect(px, w, h, 0, 0, l->panel_w, h, C_PANEL);

    /* 3. разделитель — последний пиксель панели */
    rect(px, w, h, l->panel_w - 1, 0, 1, h, C_BORDER);

    /* 4. марка в шапке */
    rect(px, w, h, l->mark_x, l->mark_y, l->mark_size, l->mark_size, C_ACCENT);

    /* 5. пункты меню */
    for (i = 0; i < MENU_COUNT; ++i) {
        item_draw(px, l, i, i == sel);
    }
}
