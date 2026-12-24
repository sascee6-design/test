/* layout.c — геометрия за одно умножение: 3 целых числа на весь кадр. */
#include "layout.h"

#include "theme.h"

int layout_sidebar_width(int width)
{
    return (int)((long long)width * SIDEBAR_NUM / SIDEBAR_DEN);
}

void layout_measure(layout_t *out, int width, int height)
{
    out->width = width;
    out->height = height;
    out->panel_w = layout_sidebar_width(width);
}
