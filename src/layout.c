/* layout.c — расчёт сетки за один линейный проход. */
#include "layout.h"

#include "theme.h"

static int max_i(int a, int b) { return a > b ? a : b; }
static int pm(int value, int per_mille) { return (int)((long long)value * per_mille / 1000); }
static int ppm(int value, int parts_per_million) { return (int)((long long)value * parts_per_million / 1000000); }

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
    out->width = width;
    out->height = height;

    out->panel_w = layout_sidebar_width(width);
    out->pad_x = max_i(8, (int)((long long)out->panel_w * PAD_X_PM / 1000));

    out->title_scale = max_i(2, ppm(height, SCALE_TITLE_PPM));
    out->body_scale = max_i(2, ppm(height, SCALE_BODY_PPM));
    out->small_scale = max_i(1, ppm(height, SCALE_SMALL_PPM));
    out->track = max_i(1, out->small_scale);

    {
        const int title_line = out->title_scale * 7;
        const int small_line = out->small_scale * 7;
        const int header_y = pm(height, TITLE_Y_PM);

        out->mark_size = max_i(6, pm(height, MARK_PM));
        out->word_x = out->pad_x + out->mark_size + out->pad_x / 2;
        out->word_y = header_y;
        out->mark_y = header_y + (title_line - out->mark_size) / 2;

        out->sub_x = out->word_x;
        out->sub_y = header_y + title_line + pm(height, 8);

        out->rule_header_y = out->sub_y + small_line + pm(height, RULE_GAP_PM);
    }

    out->item_h = max_i(18, pm(height, ITEM_H_PM));
    out->item_step = out->item_h + max_i(2, pm(height, ITEM_GAP_PM));
    out->item_x = out->pad_x;
    out->item_w = max_i(32, out->panel_w - 2 * out->pad_x);
    out->item_y0 = pm(height, MENU_Y_PM);
    out->item_text_x = out->item_x + max_i(6, out->pad_x / 2);

    out->rule_footer_y = pm(height, FOOTER_PM);
    out->footer_x = out->pad_x;
    out->footer_text_y = out->rule_footer_y + pm(height, 12);
}
