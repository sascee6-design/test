/*
 * png.c — запись и чтение PNG на zlib. Без внешних зависимостей, кроме zlib.
 * Пишем фильтром "Up" (вторая строка и далее): для монохромных полос это
 * даёт длинные нулевые последовательности и компактный файл.
 */
#include "png.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <zlib.h>

#define PNG_SIG_LEN 8

static const uint8_t PNG_SIG[PNG_SIG_LEN] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};

static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

static uint32_t get32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static int chunk_write(FILE *f, const char *type, const uint8_t *data, uint32_t len)
{
    uint8_t head[8];
    uint8_t tail[4];
    uint32_t crc = crc32(0L, Z_NULL, 0);

    put32(head, len);
    memcpy(head + 4, type, 4);

    crc = crc32(crc, (const Bytef *)type, 4);
    if (len > 0) {
        crc = crc32(crc, data, len);
    }
    put32(tail, crc);

    if (fwrite(head, 1, sizeof head, f) != sizeof head) {
        return -1;
    }
    if (len > 0 && fwrite(data, 1, len, f) != len) {
        return -1;
    }
    if (fwrite(tail, 1, sizeof tail, f) != sizeof tail) {
        return -1;
    }
    return 0;
}

int png_write_rgba(const char *path, const uint8_t *rgba, int width, int height)
{
    const size_t stride = (size_t)width * 4u;
    const size_t raw_len = (stride + 1u) * (size_t)height;
    const int comp_level = 9;

    uint8_t *raw = NULL;
    uint8_t *comp = NULL;
    uLongf comp_len;
    uint8_t ihdr[13];
    FILE *f = NULL;
    int y;
    int rc = -1;

    if (width <= 0 || height <= 0 || rgba == NULL) {
        return -1;
    }

    raw = (uint8_t *)malloc(raw_len);
    if (raw == NULL) {
        return -1;
    }

    for (y = 0; y < height; ++y) {
        const uint8_t *cur = rgba + (size_t)y * stride;
        uint8_t *dst = raw + (size_t)y * (stride + 1u);
        if (y == 0) {
            dst[0] = 0;                                  /* фильтр None */
            memcpy(dst + 1, cur, stride);
        } else {
            const uint8_t *prev = rgba + (size_t)(y - 1) * stride;
            size_t i;
            dst[0] = 2;                                  /* фильтр Up */
            for (i = 0; i < stride; ++i) {
                dst[1 + i] = (uint8_t)(cur[i] - prev[i]);
            }
        }
    }

    comp_len = compressBound((uLong)raw_len);
    comp = (uint8_t *)malloc((size_t)comp_len);
    if (comp == NULL) {
        goto done;
    }
    if (compress2(comp, &comp_len, raw, (uLong)raw_len, comp_level) != Z_OK) {
        goto done;
    }

    put32(ihdr + 0, (uint32_t)width);
    put32(ihdr + 4, (uint32_t)height);
    ihdr[8] = 8;   /* 8 бит на канал */
    ihdr[9] = 6;   /* RGBA */
    ihdr[10] = 0;  /* deflate */
    ihdr[11] = 0;  /* фильтрация */
    ihdr[12] = 0;  /* без интерлейса */

    f = fopen(path, "wb");
    if (f == NULL) {
        goto done;
    }
    if (fwrite(PNG_SIG, 1, PNG_SIG_LEN, f) != PNG_SIG_LEN) {
        goto done;
    }
    if (chunk_write(f, "IHDR", ihdr, sizeof ihdr) != 0) {
        goto done;
    }
    if (chunk_write(f, "IDAT", comp, (uint32_t)comp_len) != 0) {
        goto done;
    }
    if (chunk_write(f, "IEND", NULL, 0) != 0) {
        goto done;
    }
    rc = 0;

done:
    if (f != NULL) {
        if (fclose(f) != 0) {
            rc = -1;
        }
    }
    free(comp);
    free(raw);
    return rc;
}

static uint8_t paeth(int a, int b, int c)
{
    const int p = a + b - c;
    const int pa = abs(p - a);
    const int pb = abs(p - b);
    const int pc = abs(p - c);
    if (pa <= pb && pa <= pc) {
        return (uint8_t)a;
    }
    return (uint8_t)(pb <= pc ? b : c);
}

int png_read_rgba(const char *path, uint8_t **rgba, int *width, int *height)
{
    FILE *f = NULL;
    uint8_t *file_data = NULL;
    long file_size;
    uint8_t *idat = NULL;
    size_t idat_len = 0;
    uint8_t *raw = NULL;
    uint8_t *out = NULL;
    int w = 0;
    int h = 0;
    int color_type = -1;
    int bit_depth = 0;
    int interlace = 0;
    size_t pos = PNG_SIG_LEN;
    int rc = -1;

    if (rgba == NULL || width == NULL || height == NULL) {
        return -1;
    }

    f = fopen(path, "rb");
    if (f == NULL) {
        return -1;
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        goto done;
    }
    file_size = ftell(f);
    if (file_size <= PNG_SIG_LEN) {
        goto done;
    }
    rewind(f);
    file_data = (uint8_t *)malloc((size_t)file_size);
    if (file_data == NULL) {
        goto done;
    }
    if (fread(file_data, 1, (size_t)file_size, f) != (size_t)file_size) {
        goto done;
    }
    if (memcmp(file_data, PNG_SIG, PNG_SIG_LEN) != 0) {
        goto done;
    }

    while (pos + 12u <= (size_t)file_size) {
        const uint32_t len = get32(file_data + pos);
        const char *type = (const char *)(file_data + pos + 4);
        const uint8_t *data = file_data + pos + 8;

        if (pos + 12u + (size_t)len > (size_t)file_size) {
            goto done;
        }
        if (memcmp(type, "IHDR", 4) == 0 && len >= 13) {
            w = (int)get32(data + 0);
            h = (int)get32(data + 4);
            bit_depth = data[8];
            color_type = data[9];
            interlace = data[12];
        } else if (memcmp(type, "IDAT", 4) == 0) {
            uint8_t *grown = (uint8_t *)realloc(idat, idat_len + (size_t)len);
            if (grown == NULL) {
                goto done;
            }
            idat = grown;
            memcpy(idat + idat_len, data, len);
            idat_len += len;
        } else if (memcmp(type, "IEND", 4) == 0) {
            break;
        }
        pos += 12u + (size_t)len;
    }

    if (w <= 0 || h <= 0 || bit_depth != 8 || color_type != 6 || interlace != 0 || idat == NULL) {
        goto done;
    }

    {
        const size_t stride = (size_t)w * 4u;
        const size_t raw_len = (stride + 1u) * (size_t)h;
        uLongf raw_size = (uLongf)raw_len;
        int y;

        raw = (uint8_t *)malloc(raw_len);
        out = (uint8_t *)malloc(stride * (size_t)h);
        if (raw == NULL || out == NULL) {
            goto done;
        }
        if (uncompress(raw, &raw_size, idat, (uLong)idat_len) != Z_OK || raw_size != raw_len) {
            goto done;
        }

        for (y = 0; y < h; ++y) {
            const uint8_t *src = raw + (size_t)y * (stride + 1u);
            const uint8_t filter = src[0];
            const uint8_t *prev = (y > 0) ? out + (size_t)(y - 1) * stride : NULL;
            uint8_t *dst = out + (size_t)y * stride;
            size_t i;

            for (i = 0; i < stride; ++i) {
                const int a = (i >= 4u) ? dst[i - 4u] : 0;
                const int b = prev != NULL ? prev[i] : 0;
                const int c = (prev != NULL && i >= 4u) ? prev[i - 4u] : 0;
                const int value = src[1 + i];
                int predict = 0;

                switch (filter) {
                case 0: predict = 0; break;
                case 1: predict = a; break;
                case 2: predict = b; break;
                case 3: predict = (a + b) / 2; break;
                case 4: predict = paeth(a, b, c); break;
                default: goto done;
                }
                dst[i] = (uint8_t)(value + predict);
            }
        }
    }

    *rgba = out;
    *width = w;
    *height = h;
    out = NULL;
    rc = 0;

done:
    if (f != NULL) {
        fclose(f);
    }
    free(out);
    free(raw);
    free(idat);
    free(file_data);
    return rc;
}
