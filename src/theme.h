/*
 * theme.h — палитра, сетка и тексты. Только серые цвета: R == G == B.
 * Все отступы в промилле (1/1000) от нужной стороны кадра — только целые числа.
 */
#ifndef THEME_H
#define THEME_H

#include <stdint.h>

/* палитра: 0xAARRGGBB, каналы R/G/B равны */
#define C_GAME      0xFF000000u
#define C_PANEL     0xFF0E0E0Eu
#define C_SEL       0xFF1C1C1Cu
#define C_BORDER    0xFF2A2A2Au
#define C_ACCENT    0xFFF2F2F2u
#define C_TEXT      0xFFE6E6E6u
#define C_TEXT_DIM  0xFF6F6F6Fu

/* сайдбар слева: ровно 33.3% ширины и 100% высоты */
#define SIDEBAR_NUM 333
#define SIDEBAR_DEN 1000

#define PAD_X_PM     90   /* 9.0% ширины сайдбара */
#define TITLE_Y_PM   92   /* 9.2% высоты — верх шапки */
#define MARK_PM      20   /* 2.0% высоты — сторона марки */
#define RULE_GAP_PM  26   /* 2.6% высоты — воздух под шапкой */
#define MENU_Y_PM    400  /* 40% высоты — начало меню */
#define ITEM_H_PM    46   /* 4.6% высоты — высота пункта */
#define ITEM_GAP_PM  16   /* 1.6% высоты — зазор между пунктами */
#define FOOTER_PM    928  /* 92.8% высоты — линия футера */
#define MENU_COUNT   4

/* кегли пиксельного шрифта: масштаб в ppm от высоты кадра
 * (сколько пикселей экрана на один пиксель глифа) */
#define SCALE_TITLE_PPM 3800  /* 4 при 1080p */
#define SCALE_BODY_PPM  2800  /* 3 при 1080p */
#define SCALE_SMALL_PPM 1900  /* 2 при 1080p */

extern const char *const MENU_LABELS[MENU_COUNT];
extern const char WORDMARK[];
extern const char SUBTITLE[];
extern const char SECTION_TITLE[];
extern const char HINT[];
extern const char VERSION_TEXT[];

#endif /* THEME_H */
