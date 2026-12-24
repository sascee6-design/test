/*
 * render.c — растеризатор кадра. Горячий путь — только прямоугольники,
 * без аллокаций и без ветвлений внутри пиксельного цикла.
 */
#include "render.h"

/* 0xRRGGBB -> 32-битное слово в памяти как R,G,B,A (RGBA8888). */
#if defined(__BYTE_ORDER__) && (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
#  define BR_PACK(rgb) ((0xFF000000u) | ((uint32_t)(rgb) & 0x00FFFFFFu))
#else
#  define BR_PACK(rgb) ((0xFF000000u) | (((uint32_t)(rgb) & 0x000000FFu) << 16) | \
                        (((uint32_t)(rgb) & 0x0000FF00u)) |                         \
                        (((uint32_t)(rgb) & 0x00FF0000u) >> 16))
#endif

/* Заливка прямоугольника с отсечением по границам кадра. */
static inline void br_rect(uint32_t *restrict px, int32_t w, int32_t h,
                           int32_t x, int32_t y, int32_t rw, int32_t rh,
                           uint32_t color)
{
    int32_t x0 = x < 0 ? 0 : x;
    int32_t y0 = y < 0 ? 0 : y;
    int32_t x1 = x + rw;
    int32_t y1 = y + rh;

    if (x1 > w) x1 = w;
    if (y1 > h) y1 = h;
    if (x0 >= x1 || y0 >= y1) return;

    const int32_t span = x1 - x0;
    uint32_t *row = px + (intptr_t)y0 * (intptr_t)w + x0;

    for (int32_t yy = y0; yy < y1; ++yy, row += w) {
        uint32_t *dst = row;
        for (int32_t i = 0; i < span; ++i) dst[i] = color;
    }
}

void br_draw(uint8_t *pixels, const br_geom *g)
{
    if (pixels == 0 || g == 0) return;

    const int32_t w = g->width;
    const int32_t h = g->height;
    if (w <= 0 || h <= 0 || g->panel_w <= 0 || g->panel_w >= w) return;

    uint32_t *px = (uint32_t *)pixels;

    /* 1. игровая зона справа — чистый чёрный, один прямоугольник */
    br_rect(px, w, h, g->panel_w, 0, w - g->panel_w, h, BR_PACK(g->c_game));

    /* 2. панель сайдбара — 33.3% ширины на всю высоту */
    br_rect(px, w, h, 0, 0, g->panel_w, h, BR_PACK(g->c_panel));

    /* 3. разделитель: волосяная линия внутри панели, на её последнем пикселе */
    br_rect(px, w, h, g->panel_w - 1, 0, 1, h, BR_PACK(g->c_border));

    /* 4. марка в шапке */
    br_rect(px, w, h, g->mark_x, g->mark_y, g->mark_size, g->mark_size,
            BR_PACK(g->c_accent));

    /* 5. волосяные линии шапки и футера */
    br_rect(px, w, h, g->item_x, g->rule_header_y, g->item_w, 1, BR_PACK(g->c_border));
    br_rect(px, w, h, g->item_x, g->rule_footer_y, g->item_w, 1, BR_PACK(g->c_border));

    /* 6. выбранный пункт: подложка + акцентная полоска слева */
    if (g->sel >= 0) {
        const int32_t y = g->item_y0 + g->sel * g->item_step;
        br_rect(px, w, h, g->item_x, y, g->item_w, g->item_h, BR_PACK(g->c_sel));
        br_rect(px, w, h, g->item_x, y, 2, g->item_h, BR_PACK(g->c_accent));
    }
}

const char *br_version(void)
{
    return "blackrender 1.0.0";
}
