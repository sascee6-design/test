/*
 * render.h — монохромный растеризатор кадра на чистом C.
 *
 * Никаких зависимостей: ни SDL, ни Python.h. Библиотека получает указатель на
 * буфер RGBA8888 и один раз за вызов рисует весь кадр (панель, линии, выделение).
 * Порядок полей br_geom жёстко совпадает с ctypes.Structure в render.py.
 */
#ifndef BLACKRENDER_H
#define BLACKRENDER_H

#include <stdint.h>

/* Экспорт символов при -fvisibility=hidden. */
#if defined(_WIN32)
#  define BR_API __declspec(dllexport)
#elif defined(__GNUC__)
#  define BR_API __attribute__((visibility("default")))
#else
#  define BR_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    /* размер кадра */
    int32_t  width;
    int32_t  height;
    /* сайдбар: ровно 33.3% ширины, 100% высоты */
    int32_t  panel_w;
    /* геометрия пунктов меню */
    int32_t  item_x;
    int32_t  item_w;
    int32_t  item_h;
    int32_t  item_y0;
    int32_t  item_step;
    /* индекс выбранного пункта; -1 — ничего не выделено */
    int32_t  sel;
    /* квадратная марка в шапке */
    int32_t  mark_x;
    int32_t  mark_y;
    int32_t  mark_size;
    /* волосяные линии */
    int32_t  rule_header_y;
    int32_t  rule_footer_y;
    /* палитра, 0xRRGGBB */
    uint32_t c_panel;
    uint32_t c_sel;
    uint32_t c_border;
    uint32_t c_accent;
    uint32_t c_game;
} br_geom;

#define BR_GEOM_FIELDS 19
#define BR_GEOM_ABI 1

/* Рисует весь кадр в pixels (RGBA8888, width*height*4 байт).
 * Ноль аллокаций, ноль ветвлений на пиксель, линейный обход прямоугольников. */
BR_API void br_draw(uint8_t *pixels, const br_geom *g);

BR_API const char *br_version(void);

#ifdef __cplusplus
}
#endif

#endif /* BLACKRENDER_H */
