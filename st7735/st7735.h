#ifndef ST7735_H
#define ST7735_H

#include "pico/stdlib.h"
#include "hardware/spi.h"

// Use DMA?
#define USE_DMA 1

#define INITR_GREENTAB 0x00
#define INITR_REDTAB 0x01
#define INITR_BLACKTAB 0x02
#define INITR_18GREENTAB INITR_GREENTAB
#define INITR_18REDTAB INITR_REDTAB
#define INITR_18BLACKTAB INITR_BLACKTAB
#define INITR_144GREENTAB 0x01
#define INITR_MINI160x80 0x04
#define INITR_HALLOWING 0x05

#define ST77XX_BLACK 0x0000
#define ST77XX_WHITE 0xFFFF
#define ST77XX_RED 0xF800
#define ST77XX_GREEN 0x07E0
#define ST77XX_BLUE 0x001F
#define ST77XX_CYAN 0x07FF
#define ST77XX_MAGENTA 0xF81F
#define ST77XX_YELLOW 0xFFE0
#define ST77XX_ORANGE 0xFC00

struct ST7735_struct
{
    int pin_cs, pin_dc, pin_rst, pin_sck, pin_tx;
    uint8_t tabcolor;

    spi_inst_t *spiport;

    uint16_t _colstart, _rowstart, _colstart2, _rowstart2;
    int16_t _xstart, _ystart;

    uint16_t width, height;
    uint8_t rotation;

    uint8_t busy;
};
typedef struct ST7735_struct ST7735_t;

void LCD_initDisplay(ST7735_t *lcd, uint8_t options);
void LCD_setRotation(ST7735_t *lcd, uint8_t m);

void LCD_WriteBitmap(ST7735_t *lcd, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t *bitmap);
void LCD_fill(ST7735_t *lcd, uint16_t color);
void LCD_WritePixel(ST7735_t *lcd, int x, int y, uint16_t col);

uint8_t LCD_isBusy(ST7735_t *lcd);

#define LCD_clear(lcd_ptr) LCD_fill(lcd_ptr, ST77XX_BLACK)
#define LCD_wait_ready(lcd_ptr) while(LCD_isBusy(lcd_ptr));

#endif
