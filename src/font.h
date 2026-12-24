/*
 * font.h — собственный пиксельный шрифт 5x7 (латиница + кириллица, заглавные).
 * Ноль зависимостей, ноль растеризации: глифы — это биты, поэтому кадр
 * побайтно одинаков на любой машине и на любом шрифтовом окружении.
 */
#ifndef FONT_H
#define FONT_H

#include <stdint.h>

#define FONT_GLYPH_W 5
#define FONT_GLYPH_H 7

/* Разбирает таблицу глифов. Вызывается один раз при старте. */
void font_init(void);

/* Высота строки в пикселях при данном масштабе. */
int font_height(int scale);

/* Ширина строки (UTF-8) в пикселях. */
int font_width(const char *text, int scale, int track);

/* Рисует строку в ARGB-буфер. Всё за границами кадра отсекается. */
void font_draw(uint32_t *px, int w, int h, int x, int y,
               int scale, int track, const char *text, uint32_t color);

#endif /* FONT_H */
