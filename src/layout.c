/* layout.c — расчёт сетки за один линейный проход: 12 умножений и сдвигов. */
#include "layout.h"

#include "theme.h"

static int max_i(int a, int b) { return a > b ? a : b; }
static int pm(int value, int per_mille) { return (int)((long long)value * per_mille / 1000); }

int layout_sidebar_width(int width)
{
    return (int)((long long)width * SIDEBAR_NUM / SIDEBAR_DEN);
}

int layout_item_y(const layout_t *l, int index)
{
    return l->item_y0 + index * l->item_step;
}

void layout_measure(layout_t *out, int width, int height)
{
    int block_h;
    int gap;

    out->width = width;
    out->height = height;

    out->panel_w = layout_sidebar_width(width);
    out->pad_x = max_i(8, pm(out->panel_w, PAD_X_PM));

    out->mark_size = max_i(6, pm(height, MARK_PM));
    out->mark_x = out->pad_x;
    out->mark_y = out->pad_x;

    out->item_h = max_i(14, pm(height, ITEM_H_PM));
    gap = max_i(2, pm(height, ITEM_GAP_PM));
    out->item_step = out->item_h + gap;

    out->item_x = out->pad_x;
    out->item_w = max_i(32, out->panel_w - 2 * out->pad_x);

    /* блок меню выровнен по центру панели — без единой константы «на глаз» */
    block_h = MENU_COUNT * out->item_h + (MENU_COUNT - 1) * gap;
    out->item_y0 = (height - block_h) / 2;

    out->bar_x = out->item_x + max_i(6, out->pad_x / 2);
    out->bar_h = max_i(4, (int)((long long)out->item_h * BAR_H_PM / 1000));

    out->dot_size = max_i(4, pm(height, DOT_PM));
    out->dot_x = out->item_x + out->item_w - max_i(6, out->pad_x / 2) - out->dot_size;
}
