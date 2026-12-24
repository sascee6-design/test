/*
 * raster.h — растеризатор кадра. Только прямоугольники, один проход, ноль
 * аллокаций. Буфер: width*height 32-битных слов 0xAARRGGBB (ARGB8888).
 *
 * Два режима:
 *   raster_frame — весь кадр (старт, смена разрешения, скриншот);
 *   raster_item  — только один пункт меню (наведение мыши, стрелки).
 */
#ifndef RASTER_H
#define RASTER_H

#include <stdint.h>

#include "layout.h"

typedef struct {
    int x;
    int y;
    int w;
    int h;
} rect_t;

/* Рисует весь кадр. */
void raster_frame(uint32_t *px, const layout_t *l, int sel);

/* Перерисовывает ровно один пункт (active = 0/1) и возвращает его границы —
 * их же отдаём в SDL_UpdateTexture, чтобы не гонять весь кадр. */
rect_t raster_item(uint32_t *px, const layout_t *l, int index, int active);

#endif /* RASTER_H */
