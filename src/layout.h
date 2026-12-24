/*
 * layout.h — геометрия кадра. Только целые числа, никакой плавающей точки
 * и никаких шрифтов: всё, что рисуется, — прямоугольники.
 */
#ifndef LAYOUT_H
#define LAYOUT_H

typedef struct {
    int width;
    int height;

    int panel_w;      /* сайдбар: 33.3% ширины */
    int pad_x;

    int mark_x;       /* квадратная марка в шапке */
    int mark_y;
    int mark_size;

    int item_x;       /* блок меню */
    int item_w;
    int item_h;
    int item_y0;
    int item_step;

    int bar_x;        /* полоса пункта */
    int bar_h;

    int dot_x;        /* индикатор справа */
    int dot_size;
} layout_t;

void layout_measure(layout_t *out, int width, int height);
int layout_item_y(const layout_t *l, int index);
int layout_sidebar_width(int width);

#endif /* LAYOUT_H */
