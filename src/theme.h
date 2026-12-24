/*
 * theme.h — палитра и сетка. Только серые цвета (R == G == B) и только
 * целые числа: один и тот же кадр побайтно на любой машине.
 *
 * В интерфейсе нет ни одной буквы — меню собрано из чистых прямоугольников.
 */
#ifndef THEME_H
#define THEME_H

#include <stdint.h>

/* палитра: 0xAARRGGBB, каналы R/G/B равны. Ровно шесть оттенков на весь кадр. */
#define C_GAME    0xFF000000u   /* игровая зона — чистый чёрный */
#define C_PANEL   0xFF0E0E0Eu   /* панель меню */
#define C_SEL     0xFF1C1C1Cu   /* подложка выбранного пункта */
#define C_BORDER  0xFF2A2A2Au   /* разделитель */
#define C_BAR     0xFF3A3A3Au   /* полоса пункта */
#define C_ACCENT  0xFFF2F2F2u   /* активный пункт */

/* сайдбар слева: ровно 33.3% ширины и 100% высоты */
#define SIDEBAR_NUM 333
#define SIDEBAR_DEN 1000

#define MENU_COUNT 4

/* отступы в промилле (1/1000) от нужной стороны кадра */
#define PAD_X_PM    90   /* 9.0% ширины сайдбара */
#define MARK_PM     20   /* 2.0% высоты — сторона марки */
#define ITEM_H_PM   46   /* 4.6% высоты — высота пункта */
#define ITEM_GAP_PM 16   /* 1.6% высоты — зазор между пунктами */
#define BAR_H_PM   220   /* 22% высоты пункта — толщина полосы */
#define DOT_PM      11   /* 1.1% высоты — сторона индикатора */

/* длины полос пунктов: промилле от ширины пункта (меню «без текста») */
extern const int ITEM_BAR_PM[MENU_COUNT];

#endif /* THEME_H */
