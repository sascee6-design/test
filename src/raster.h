/*
 * raster.h — растеризатор кадра. Один вызов = один готовый кадр.
 * Буфер: width*height 32-битных слов 0xAARRGGBB (SDL_PIXELFORMAT_ARGB8888).
 */
#ifndef RASTER_H
#define RASTER_H

#include <stdint.h>

#include "layout.h"

void raster_frame(uint32_t *px, const layout_t *l, int sel);

#endif /* RASTER_H */
