/*
 * png.h — минимальный PNG: запись RGBA и чтение RGBA через zlib.
 * Ничего лишнего: 8 бит на канал, без интерлейса, фильтры по строкам.
 */
#ifndef PNG_H
#define PNG_H

#include <stdint.h>

/* Пишет RGBA-буфер (width*height*4 байт) в PNG. 0 — успех. */
int png_write_rgba(const char *path, const uint8_t *rgba, int width, int height);

/* Читает PNG (8 бит/канал, RGBA). Буфер выделяется, освобождает вызывающий. */
int png_read_rgba(const char *path, uint8_t **rgba, int *width, int *height);

#endif /* PNG_H */
