/*
 * raster.c — весь кадр за один проход: прямоугольники + пиксельный шрифт.
 * Ноль аллокаций, ноль ветвлений в пиксельном цикле, всё в целых числах.
 */
#include "raster.h"

#include <stdio.h>

#include "font.h"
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

static void text_right(uint32_t *px, int w, int h, int right_x, int y,
                       int scale, const char *text, uint32_t color)
{
    font_draw(px, w, h, right_x - font_width(text, scale, 0), y, scale, 0, text, color);
}

void raster_frame(uint32_t *px, const layout_t *l, int sel)
{
    const int w = l->width;
    const int h = l->height;
    const int panel = l->panel_w;
    const int right = l->item_x + l->item_w;
    const int body_h = font_height(l->body_scale);
    int i;

    /* 1. игровая зона справа — чистый чёрный */
    rect(px, w, h, panel, 0, w - panel, h, C_GAME);

    /* 2. панель: 33.3% ширины на всю высоту */
    rect(px, w, h, 0, 0, panel, h, C_PANEL);

    /* 3. разделитель — последний пиксель панели */
    rect(px, w, h, panel - 1, 0, 1, h, C_BORDER);

    /* 4. марка в шапке */
    rect(px, w, h, l->mark_x, l->mark_y, l->mark_size, l->mark_size, C_ACCENT);

    /* 5. волосяные линии */
    rect(px, w, h, l->item_x, l->rule_header_y, l->item_w, 1, C_BORDER);
    rect(px, w, h, l->item_x, l->rule_footer_y, l->item_w, 1, C_BORDER);

    /* 6. выбранный пункт: подложка + акцентная полоска слева */
    if (sel >= 0 && sel < MENU_COUNT) {
        const int y = layout_item_y(l, sel);
        rect(px, w, h, l->item_x, y, l->item_w, l->item_h, C_SEL);
        rect(px, w, h, l->item_x, y, 2, l->item_h, C_ACCENT);
    }

    /* 7. типографика */
    font_draw(px, w, h, l->word_x, l->word_y, l->title_scale, l->title_scale,
              WORDMARK, C_ACCENT);
    font_draw(px, w, h, l->sub_x, l->sub_y, l->small_scale, l->track,
              SUBTITLE, C_TEXT_DIM);

    font_draw(px, w, h, l->item_text_x,
              l->item_y0 - font_height(l->small_scale) - l->small_scale * 2,
              l->small_scale, l->track, SECTION_TITLE, C_TEXT_DIM);

    for (i = 0; i < MENU_COUNT; ++i) {
        char number[4];
        const int top = layout_item_y(l, i) + (l->item_h - body_h) / 2;
        const uint32_t color = (i == sel) ? C_ACCENT : C_TEXT;

        font_draw(px, w, h, l->item_text_x, top, l->body_scale, 0,
                  MENU_LABELS[i], color);

        number[0] = (char)('0' + (i + 1) / 10);
        number[1] = (char)('0' + (i + 1) % 10);
        number[2] = '\0';
        text_right(px, w, h, right - l->pad_x / 2,
                   top + (body_h - font_height(l->small_scale)) / 2,
                   l->small_scale, number, C_TEXT_DIM);
    }

    font_draw(px, w, h, l->footer_x, l->footer_text_y, l->small_scale, l->track,
              HINT, C_TEXT_DIM);
    text_right(px, w, h, right - l->pad_x / 2, l->footer_text_y,
               l->small_scale, VERSION_TEXT, C_TEXT_DIM);
}
