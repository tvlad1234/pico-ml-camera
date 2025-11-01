#ifndef _GFX_H
#define _GFX_H

#include <stdint.h>
#include <string.h>

#define GFX_PRINTBUF_SIZE 64

struct gfx_struct
{
	uint16_t *canvas;
	uint16_t width, height;

	int16_t cursor_x, cursor_y;
	uint16_t textsize_x, textsize_y;
	char print_buf[GFX_PRINTBUF_SIZE];

	uint16_t color_text, color_bg, clear_color;
};

typedef struct gfx_struct gfx_t;

void gfx_init(gfx_t *gfx, uint16_t *gfx_canvas, uint16_t w, uint16_t h);

void gfx_draw_pixel(gfx_t *gfx, uint16_t x, uint16_t y, uint16_t color);

void gfx_clear(gfx_t *gfx);
void gfx_fill(gfx_t *gfx, uint16_t color);

void gfx_draw_line(gfx_t *gfx, int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color);
void gfx_draw_fast_v_line(gfx_t *gfx, int16_t x, int16_t y, int16_t h, uint16_t color);
void gfx_draw_fast_h_line(gfx_t *gfx, int16_t x, int16_t y, int16_t w, uint16_t color);

void gfx_draw_circle(gfx_t *gfx, int16_t x0, int16_t y0, int16_t r, uint16_t color);
void gfx_draw_rect(gfx_t *gfx, int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);
void gfx_fill_rect(gfx_t *gfx, int16_t x, int16_t y, int16_t w, int16_t h, uint16_t color);

void gfx_draw_char(gfx_t *gfx, int16_t x, int16_t y, unsigned char c, uint16_t color, uint16_t bg, uint8_t size_x, uint8_t size_y);
void gfx_write_char(gfx_t *gfx, char c);

void gfx_print_string(gfx_t *gfx, char s[]);
void gfx_printf(gfx_t *gfx, const char *format, ...);

void gfx_set_cursor(gfx_t *gfx, int16_t x, int16_t y);
void gfx_set_text_color(gfx_t *gfx, uint16_t c, uint16_t bg);
void gfx_set_text_size(gfx_t *gfx, uint16_t s);

void gfx_draw_bmp_1bpp(gfx_t *gfx, int16_t x, int16_t y, const uint8_t bitmap[], int16_t w, int16_t h, uint16_t color);
void gfx_draw_bmp_rgb565(gfx_t *gfx, int16_t x, int16_t y, const uint16_t bitmap[], int16_t w, int16_t h);

#endif /* _GFX_H */
