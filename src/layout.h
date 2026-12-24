/*
 * layout.h — геометрия кадра. Вся сетка кадра — два прямоугольника:
 * панель слева и игровая зона справа. Никакой плавающей точки, никаких шрифтов.
 */
#ifndef LAYOUT_H
#define LAYOUT_H

typedef struct {
    int width;
    int height;
    int panel_w;   /* сайдбар: 33.3% ширины, 100% высоты */
} layout_t;

void layout_measure(layout_t *out, int width, int height);
int layout_sidebar_width(int width);

#endif /* LAYOUT_H */
