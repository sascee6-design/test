/*
 * layout.h — геометрия кадра. Чистые целые числа, никакой плавающей точки:
 * один и тот же кадр получается побайтно на любой машине и любом разрешении.
 */
#ifndef LAYOUT_H
#define LAYOUT_H

typedef struct {
    int width;
    int height;
    int panel_w;        /* сайдбар: 33.3% ширины */
    int pad_x;

    int mark_x;
    int mark_y;
    int mark_size;

    int word_x;
    int word_y;
    int sub_x;
    int sub_y;

    int rule_header_y;
    int rule_footer_y;

    int item_x;
    int item_w;
    int item_h;
    int item_y0;
    int item_step;
    int item_text_x;

    int footer_x;
    int footer_text_y;

    int title_scale;
    int body_scale;
    int small_scale;
    int track;          /* разрядка заглавных, в пикселях */
} layout_t;

void layout_measure(layout_t *out, int width, int height);
int layout_item_y(const layout_t *l, int index);
int layout_sidebar_width(int width);

#endif /* LAYOUT_H */
