#include "pico/stdlib.h"
#include "hardware/spi.h"
#include "hardware/dma.h"

#include "st7735.h"
#include "st7735_regs.h"

static volatile ST7735_t *dma_lcd;

static const uint8_t Bcmd[] = {       // Init commands for 7735B screens
    18,                               // 18 commands in list:
    ST77XX_SWRESET, ST_CMD_DELAY,     //  1: Software reset, no args, w/delay
    50,                               //     50 ms delay
    ST77XX_SLPOUT, ST_CMD_DELAY,      //  2: Out of sleep mode, no args, w/delay
    255,                              //     255 = max (500 ms) delay
    ST77XX_COLMOD, 1 + ST_CMD_DELAY,  //  3: Set color mode, 1 arg + delay:
    0x05,                             //     16-bit color
    10,                               //     10 ms delay
    ST7735_FRMCTR1, 3 + ST_CMD_DELAY, //  4: Frame rate control, 3 args + delay:
    0x00,                             //     fastest refresh
    0x06,                             //     6 lines front porch
    0x03,                             //     3 lines back porch
    10,                               //     10 ms delay
    ST77XX_MADCTL, 1,                 //  5: Mem access ctl (directions), 1 arg:
    0x08,                             //     Row/col addr, bottom-top refresh
    ST7735_DISSET5, 2,                //  6: Display settings #5, 2 args:
    0x15,                             //     1 clk cycle nonoverlap, 2 cycle gate
                                      //     rise, 3 cycle osc equalize
    0x02,                             //     Fix on VTL
    ST7735_INVCTR, 1,                 //  7: Display inversion control, 1 arg:
    0x0,                              //     Line inversion
    ST7735_PWCTR1, 2 + ST_CMD_DELAY,  //  8: Power control, 2 args + delay:
    0x02,                             //     GVDD = 4.7V
    0x70,                             //     1.0uA
    10,                               //     10 ms delay
    ST7735_PWCTR2, 1,                 //  9: Power control, 1 arg, no delay:
    0x05,                             //     VGH = 14.7V, VGL = -7.35V
    ST7735_PWCTR3, 2,                 // 10: Power control, 2 args, no delay:
    0x01,                             //     Opamp current small
    0x02,                             //     Boost frequency
    ST7735_VMCTR1, 2 + ST_CMD_DELAY,  // 11: Power control, 2 args + delay:
    0x3C,                             //     VCOMH = 4V
    0x38,                             //     VCOML = -1.1V
    10,                               //     10 ms delay
    ST7735_PWCTR6, 2,                 // 12: Power control, 2 args, no delay:
    0x11, 0x15,
    ST7735_GMCTRP1, 16,     // 13: Gamma Adjustments (pos. polarity), 16 args + delay:
    0x09, 0x16, 0x09, 0x20, //     (Not entirely necessary, but provides
    0x21, 0x1B, 0x13, 0x19, //      accurate colors)
    0x17, 0x15, 0x1E, 0x2B, 0x04, 0x05, 0x02, 0x0E,
    ST7735_GMCTRN1, 16 + ST_CMD_DELAY,                  // 14: Gamma Adjustments (neg. polarity), 16 args + delay:
    0x0B, 0x14, 0x08, 0x1E,                             //     (Not entirely necessary, but provides
    0x22, 0x1D, 0x18, 0x1E,                             //      accurate colors)
    0x1B, 0x1A, 0x24, 0x2B, 0x06, 0x06, 0x02, 0x0F, 10, //     10 ms delay
    ST77XX_CASET, 4,                                    // 15: Column addr set, 4 args, no delay:
    0x00, 0x02,                                         //     XSTART = 2
    0x00, 0x81,                                         //     XEND = 129
    ST77XX_RASET, 4,                                    // 16: Row addr set, 4 args, no delay:
    0x00, 0x02,                                         //     XSTART = 1
    0x00, 0x81,                                         //     XEND = 160
    ST77XX_NORON, ST_CMD_DELAY,                         // 17: Normal display on, no args, w/delay
    10,                                                 //     10 ms delay
    ST77XX_DISPON, ST_CMD_DELAY,                        // 18: Main screen turn on, no args, delay
    255},                                               //     255 = max (500 ms) delay

    Rcmd1[] = {                       // 7735R init, part 1 (red or green tab)
        15,                           // 15 commands in list:
        ST77XX_SWRESET, ST_CMD_DELAY, //  1: Software reset, 0 args, w/delay
        150,                          //     150 ms delay
        ST77XX_SLPOUT, ST_CMD_DELAY,  //  2: Out of sleep mode, 0 args, w/delay
        255,                          //     500 ms delay
        ST7735_FRMCTR1, 3,            //  3: Framerate ctrl - normal mode, 3 arg:
        0x01, 0x2C, 0x2D,             //     Rate = fosc/(1x2+40) * (LINE+2C+2D)
        ST7735_FRMCTR2, 3,            //  4: Framerate ctrl - idle mode, 3 args:
        0x01, 0x2C, 0x2D,             //     Rate = fosc/(1x2+40) * (LINE+2C+2D)
        ST7735_FRMCTR3, 6,            //  5: Framerate - partial mode, 6 args:
        0x01, 0x2C, 0x2D,             //     Dot inversion mode
        0x01, 0x2C, 0x2D,             //     Line inversion mode
        ST7735_INVCTR, 1,             //  6: Display inversion ctrl, 1 arg:
        0x07,                         //     No inversion
        ST7735_PWCTR1, 3,             //  7: Power control, 3 args, no delay:
        0xA2, 0x02,                   //     -4.6V
        0x84,                         //     AUTO mode
        ST7735_PWCTR2, 1,             //  8: Power control, 1 arg, no delay:
        0xC5,                         //     VGH25=2.4C VGSEL=-10 VGH=3 * AVDD
        ST7735_PWCTR3, 2,             //  9: Power control, 2 args, no delay:
        0x0A,                         //     Opamp current small
        0x00,                         //     Boost frequency
        ST7735_PWCTR4, 2,             // 10: Power control, 2 args, no delay:
        0x8A,                         //     BCLK/2,
        0x2A,                         //     opamp current small & medium low
        ST7735_PWCTR5, 2,             // 11: Power control, 2 args, no delay:
        0x8A, 0xEE, ST7735_VMCTR1, 1, // 12: Power control, 1 arg, no delay:
        0x0E, ST77XX_INVOFF, 0,       // 13: Don't invert display, no args
        ST77XX_MADCTL, 1,             // 14: Mem access ctl (directions), 1 arg:
        0xC8,                         //     row/col addr, bottom-top refresh
        ST77XX_COLMOD, 1,             // 15: set color mode, 1 arg, no delay:
        0x05},                        //     16-bit color

    Rcmd2green[] = {        // 7735R init, part 2 (green tab only)
        2,                  //  2 commands in list:
        ST77XX_CASET, 4,    //  1: Column addr set, 4 args, no delay:
        0x00, 0x02,         //     XSTART = 0
        0x00, 0x7F + 0x02,  //     XEND = 127
        ST77XX_RASET, 4,    //  2: Row addr set, 4 args, no delay:
        0x00, 0x01,         //     XSTART = 0
        0x00, 0x9F + 0x01}, //     XEND = 159

    Rcmd2red[] = {       // 7735R init, part 2 (red tab only)
        2,               //  2 commands in list:
        ST77XX_CASET, 4, //  1: Column addr set, 4 args, no delay:
        0x00, 0x00,      //     XSTART = 0
        0x00, 0x7F,      //     XEND = 127
        ST77XX_RASET, 4, //  2: Row addr set, 4 args, no delay:
        0x00, 0x00,      //     XSTART = 0
        0x00, 0x9F},     //     XEND = 159

    Rcmd2green144[] = {  // 7735R init, part 2 (green 1.44 tab)
        2,               //  2 commands in list:
        ST77XX_CASET, 4, //  1: Column addr set, 4 args, no delay:
        0x00, 0x00,      //     XSTART = 0
        0x00, 0x7F,      //     XEND = 127
        ST77XX_RASET, 4, //  2: Row addr set, 4 args, no delay:
        0x00, 0x00,      //     XSTART = 0
        0x00, 0x7F},     //     XEND = 127

    Rcmd2green160x80[] = { // 7735R init, part 2 (mini 160x80)
        2,                 //  2 commands in list:
        ST77XX_CASET, 4,   //  1: Column addr set, 4 args, no delay:
        0x00, 0x00,        //     XSTART = 0
        0x00, 0x4F,        //     XEND = 79
        ST77XX_RASET, 4,   //  2: Row addr set, 4 args, no delay:
        0x00, 0x00,        //     XSTART = 0
        0x00, 0x9F},       //     XEND = 159

    Rcmd3[] = {                                                                     // 7735R init, part 3 (red or green tab)
        4,                                                                          //  4 commands in list:
        ST7735_GMCTRP1, 16,                                                         //  1: Gamma Adjustments (pos. polarity), 16 args + delay:
        0x02, 0x1c, 0x07, 0x12,                                                     //     (Not entirely necessary, but provides
        0x37, 0x32, 0x29, 0x2d,                                                     //      accurate colors)
        0x29, 0x25, 0x2B, 0x39, 0x00, 0x01, 0x03, 0x10, ST7735_GMCTRN1, 16,         //  2: Gamma Adjustments (neg. polarity), 16 args + delay:
        0x03, 0x1d, 0x07, 0x06,                                                     //     (Not entirely necessary, but provides
        0x2E, 0x2C, 0x29, 0x2D,                                                     //      accurate colors)
        0x2E, 0x2E, 0x37, 0x3F, 0x00, 0x00, 0x02, 0x10, ST77XX_NORON, ST_CMD_DELAY, //  3: Normal display on, no args, w/delay
        10,                                                                         //     10 ms delay
        ST77XX_DISPON, ST_CMD_DELAY,                                                //  4: Main screen turn on, no args w/delay
        100};                                                                       //    10 ms delay                                                              //    10 ms delay

#ifdef USE_DMA
static uint dma_tx;
static dma_channel_config dma_cfg;
#endif

static void initSPI(ST7735_t *lcd)
{
    spi_init(lcd->spiport, 25000000);
    spi_set_format(lcd->spiport, 16, SPI_CPOL_1, SPI_CPOL_1, SPI_MSB_FIRST);
    gpio_set_function(lcd->pin_tx, GPIO_FUNC_SPI);
    gpio_set_function(lcd->pin_sck, GPIO_FUNC_SPI);

    gpio_init(lcd->pin_cs);
    gpio_set_dir(lcd->pin_cs, GPIO_OUT);
    gpio_put(lcd->pin_cs, 1);

    gpio_init(lcd->pin_dc);
    gpio_set_dir(lcd->pin_dc, GPIO_OUT);
    gpio_put(lcd->pin_dc, 1);

    if (lcd->pin_rst != -1)
    {
        gpio_init(lcd->pin_rst);
        gpio_set_dir(lcd->pin_rst, GPIO_OUT);
        gpio_put(lcd->pin_rst, 1);
    }

#ifdef USE_DMA
    dma_lcd = lcd;
    dma_tx = dma_claim_unused_channel(true);
    dma_cfg = dma_channel_get_default_config(dma_tx);
    channel_config_set_transfer_data_size(&dma_cfg, DMA_SIZE_16);
    channel_config_set_dreq(&dma_cfg, spi_get_dreq(lcd->spiport, true));
#endif
}

static void ST7735_Reset(ST7735_t *lcd)
{
    if (lcd->pin_rst != -1)
    {
        gpio_put(lcd->pin_rst, 0);
        sleep_ms(5);
        gpio_put(lcd->pin_rst, 1);
    }
}

static inline void ST7735_Select(ST7735_t *lcd)
{
    gpio_put(lcd->pin_cs, 0);
}

static inline void ST7735_DeSelect(ST7735_t *lcd)
{
    gpio_put(lcd->pin_cs, 1);
}

static inline void ST7735_RegCommand(ST7735_t *lcd)
{
    gpio_put(lcd->pin_dc, 0);
}

static inline void ST7735_RegData(ST7735_t *lcd)
{
    gpio_put(lcd->pin_dc, 1);
}

static inline void ST7735_WriteCommand(ST7735_t *lcd, uint8_t cmd)
{
    ST7735_RegCommand(lcd);
    spi_set_format(lcd->spiport, 8, SPI_CPOL_1, SPI_CPOL_1, SPI_MSB_FIRST);
    spi_write_blocking(lcd->spiport, &cmd, sizeof(cmd));
}

static inline void ST7735_WriteData(ST7735_t *lcd, void *buff, size_t buff_size)
{
    ST7735_RegData(lcd);
    spi_set_format(lcd->spiport, 8, SPI_CPOL_1, SPI_CPOL_1, SPI_MSB_FIRST);
    spi_write_blocking(lcd->spiport, buff, buff_size);
}

static inline void ST7735_SendCommand(ST7735_t *lcd, uint8_t commandByte, uint8_t *dataBytes,
                                      uint8_t numDataBytes)
{
    ST7735_Select(lcd);

    ST7735_WriteCommand(lcd, commandByte);
    ST7735_WriteData(lcd, dataBytes, numDataBytes);

    ST7735_DeSelect(lcd);
}

static void ST7735_displayInit(ST7735_t *lcd, const uint8_t *addr)
{

    uint8_t numCommands, cmd, numArgs;
    uint16_t ms;

    numCommands = *(addr++); // Number of commands to follow
    while (numCommands--)
    {                                // For each command...
        cmd = *(addr++);             // Read command
        numArgs = *(addr++);         // Number of args to follow
        ms = numArgs & ST_CMD_DELAY; // If hibit set, delay follows args
        numArgs &= ~ST_CMD_DELAY;    // Mask out delay bit
        ST7735_SendCommand(lcd, cmd, addr, numArgs);
        addr += numArgs;

        if (ms)
        {
            ms = *(addr++); // Read post-command delay time (ms)
            if (ms == 255)
                ms = 500; // If 255, delay for 500 ms
            sleep_ms(ms);
        }
    }
}

void LCD_setRotation(ST7735_t *lcd, uint8_t m)
{
    uint8_t madctl = 0;

    lcd->rotation = m & 3; // can't be higher than 3

    // For ST7735 with GREEN TAB (including //  HALloWing)...
    if ((lcd->tabcolor == INITR_144GREENTAB) || (lcd->tabcolor == INITR_HALLOWING))
    {
        // ...lcd->_rowstart is 3 for lcd->rotations 0&1, 1 for lcd->rotations 2&3
        lcd->_rowstart = (lcd->rotation < 2) ? 3 : 1;
    }

    switch (lcd->rotation)
    {
    case 0:
        if ((lcd->tabcolor == INITR_BLACKTAB) || (lcd->tabcolor == INITR_MINI160x80))
        {
            madctl = ST77XX_MADCTL_MX | ST77XX_MADCTL_MY | ST77XX_MADCTL_RGB;
        }
        else
        {
            madctl = ST77XX_MADCTL_MX | ST77XX_MADCTL_MY | ST7735_MADCTL_BGR;
        }

        if (lcd->tabcolor == INITR_144GREENTAB)
        {
            lcd->height = ST7735_TFTHEIGHT_128;
            lcd->width = ST7735_TFTWIDTH_128;
        }
        else if (lcd->tabcolor == INITR_MINI160x80)
        {
            lcd->height = ST7735_TFTHEIGHT_160;
            lcd->width = ST7735_TFTWIDTH_80;
        }
        else
        {
            lcd->height = ST7735_TFTHEIGHT_160;
            lcd->width = ST7735_TFTWIDTH_128;
        }
        lcd->_xstart = lcd->_colstart;
        lcd->_ystart = lcd->_rowstart;
        break;
    case 1:
        if ((lcd->tabcolor == INITR_BLACKTAB) || (lcd->tabcolor == INITR_MINI160x80))
        {
            madctl = ST77XX_MADCTL_MY | ST77XX_MADCTL_MV | ST77XX_MADCTL_RGB;
        }
        else
        {
            madctl = ST77XX_MADCTL_MY | ST77XX_MADCTL_MV | ST7735_MADCTL_BGR;
        }

        if (lcd->tabcolor == INITR_144GREENTAB)
        {
            lcd->width = ST7735_TFTHEIGHT_128;
            lcd->height = ST7735_TFTWIDTH_128;
        }
        else if (lcd->tabcolor == INITR_MINI160x80)
        {
            lcd->width = ST7735_TFTHEIGHT_160;
            lcd->height = ST7735_TFTWIDTH_80;
        }
        else
        {
            lcd->width = ST7735_TFTHEIGHT_160;
            lcd->height = ST7735_TFTWIDTH_128;
        }
        lcd->_ystart = lcd->_colstart;
        lcd->_xstart = lcd->_rowstart;
        break;
    case 2:
        if ((lcd->tabcolor == INITR_BLACKTAB) || (lcd->tabcolor == INITR_MINI160x80))
        {
            madctl = ST77XX_MADCTL_RGB;
        }
        else
        {
            madctl = ST7735_MADCTL_BGR;
        }

        if (lcd->tabcolor == INITR_144GREENTAB)
        {
            lcd->height = ST7735_TFTHEIGHT_128;
            lcd->width = ST7735_TFTWIDTH_128;
        }
        else if (lcd->tabcolor == INITR_MINI160x80)
        {
            lcd->height = ST7735_TFTHEIGHT_160;
            lcd->width = ST7735_TFTWIDTH_80;
        }
        else
        {
            lcd->height = ST7735_TFTHEIGHT_160;
            lcd->width = ST7735_TFTWIDTH_128;
        }
        lcd->_xstart = lcd->_colstart;
        lcd->_ystart = lcd->_rowstart;
        break;
    case 3:
        if ((lcd->tabcolor == INITR_BLACKTAB) || (lcd->tabcolor == INITR_MINI160x80))
        {
            madctl = ST77XX_MADCTL_MX | ST77XX_MADCTL_MV | ST77XX_MADCTL_RGB;
        }
        else
        {
            madctl = ST77XX_MADCTL_MX | ST77XX_MADCTL_MV | ST7735_MADCTL_BGR;
        }

        if (lcd->tabcolor == INITR_144GREENTAB)
        {
            lcd->width = ST7735_TFTHEIGHT_128;
            lcd->height = ST7735_TFTWIDTH_128;
        }
        else if (lcd->tabcolor == INITR_MINI160x80)
        {
            lcd->width = ST7735_TFTHEIGHT_160;
            lcd->height = ST7735_TFTWIDTH_80;
        }
        else
        {
            lcd->width = ST7735_TFTHEIGHT_160;
            lcd->height = ST7735_TFTWIDTH_128;
        }
        lcd->_ystart = lcd->_colstart;
        lcd->_xstart = lcd->_rowstart;
        break;
    }
    ST7735_SendCommand(lcd, ST77XX_MADCTL, &madctl, 1);
}

void LCD_initDisplay(ST7735_t *lcd, uint8_t options)
{

    initSPI(lcd);

    ST7735_Select(lcd);
    ST7735_Reset(lcd);
    ST7735_displayInit(lcd, Rcmd1);
    if (options == INITR_GREENTAB)
    {
        ST7735_displayInit(lcd, Rcmd2green);
        lcd->_colstart = 2;
        lcd->_rowstart = 1;
    }
    else if ((options == INITR_144GREENTAB) || (options == INITR_HALLOWING))
    {
        lcd->height = ST7735_TFTHEIGHT_128;
        lcd->width = ST7735_TFTWIDTH_128;
        ST7735_displayInit(lcd, Rcmd2green144);
        lcd->_colstart = 2;
        lcd->_rowstart = 3; // For default lcd->rotation 0
    }
    else if (options == INITR_MINI160x80)
    {
        lcd->height = ST7735_TFTWIDTH_80;
        lcd->width = ST7735_TFTHEIGHT_160;
        ST7735_displayInit(lcd, Rcmd2green160x80);
        lcd->_colstart = 24;
        lcd->_rowstart = 0;
    }
    else
    {
        // colstart, rowstart left at default '0' values
        ST7735_displayInit(lcd, Rcmd2red);
    }
    ST7735_displayInit(lcd, Rcmd3);

    // Black tab, change MADCTL color filter
    if ((options == INITR_BLACKTAB) || (options == INITR_MINI160x80))
    {
        uint8_t data = 0xC0;
        ST7735_SendCommand(lcd, ST77XX_MADCTL, &data, 1);
    }

    if (options == INITR_HALLOWING)
    {
        // //  HALlowing is simply a 1.44" green tab upside-down:
        lcd->tabcolor = INITR_144GREENTAB;
        LCD_setRotation(lcd, 2);
    }
    else
    {
        lcd->tabcolor = options;
        LCD_setRotation(lcd, 0);
    }

    // LCD_setRotation(2);
}

static void ST7735_setAddrWindow(ST7735_t *lcd, uint16_t x, uint16_t y, uint16_t w, uint16_t h)
{

    x += lcd->_xstart;
    y += lcd->_ystart;

    uint32_t xa = ((uint32_t)x << 16) | (x + w - 1);
    uint32_t ya = ((uint32_t)y << 16) | (y + h - 1);

    xa = __builtin_bswap32(xa);
    ya = __builtin_bswap32(ya);

    ST7735_WriteCommand(lcd, ST77XX_CASET);
    ST7735_WriteData(lcd, &xa, sizeof(xa));

    // row address set
    ST7735_WriteCommand(lcd, ST77XX_RASET);
    ST7735_WriteData(lcd, &ya, sizeof(ya));

    // write to RAM
    ST7735_WriteCommand(lcd, ST77XX_RAMWR);
}

uint8_t LCD_isBusy(ST7735_t *lcd)
{
    return lcd->busy;
}

#ifdef USE_DMA
static void dma_handler()
{
    // Check which channel triggered the interrupt
    uint32_t status = dma_hw->ints0;
    dma_hw->ints0 = status; // Clear interrupt flags

    if (status & (1u << dma_tx))
    {
        ST7735_DeSelect(dma_lcd);
        dma_lcd->busy = 0;
    }
}
#endif

void LCD_WriteBitmap(ST7735_t *lcd, uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t *bitmap)
{
    ST7735_Select(lcd);
    ST7735_setAddrWindow(lcd, x, y, w, h); // Clipped area
    ST7735_RegData(lcd);

#ifdef USE_DMA
    spi_set_format(lcd->spiport, 8, SPI_CPOL_1, SPI_CPOL_1, SPI_MSB_FIRST);
    dma_channel_set_irq0_enabled(dma_tx, true);
    irq_set_exclusive_handler(DMA_IRQ_0, dma_handler);
    irq_set_enabled(DMA_IRQ_0, true);

    channel_config_set_read_increment(&dma_cfg, true);
    channel_config_set_transfer_data_size(&dma_cfg, DMA_SIZE_8);

    lcd->busy = 1;

    dma_channel_configure(dma_tx, &dma_cfg,
                          &spi_get_hw(lcd->spiport)->dr, // write address
                          bitmap,                        // read address
                          2 * w * h,                     // element count (each element is of size transfer_data_size)
                          true);                         // start asap

#else
    spi_set_format(lcd->spiport, 8, SPI_CPOL_1, SPI_CPOL_1, SPI_MSB_FIRST);
    spi_write_blocking(lcd->spiport, (uint8_t *)bitmap, 2 * w * h);
    ST7735_DeSelect(lcd);
#endif
}

void LCD_fill(ST7735_t *lcd, uint16_t color)
{
    ST7735_Select(lcd);
    ST7735_setAddrWindow(lcd, 0, 0, lcd->width, lcd->height); // Clipped area
    ST7735_RegData(lcd);

#ifdef USE_DMA
    spi_set_format(lcd->spiport, 16, SPI_CPOL_1, SPI_CPOL_1, SPI_MSB_FIRST);
    dma_channel_set_irq0_enabled(dma_tx, true);
    irq_set_exclusive_handler(DMA_IRQ_0, dma_handler);
    irq_set_enabled(DMA_IRQ_0, true);

    channel_config_set_read_increment(&dma_cfg, false);
    channel_config_set_transfer_data_size(&dma_cfg, DMA_SIZE_16);

    lcd->busy = 1;
    dma_channel_configure(dma_tx, &dma_cfg,
                          &spi_get_hw(lcd->spiport)->dr, // write address
                          &color,                        // read address
                          lcd->width * lcd->height,      // element count (each element is of size transfer_data_size)
                          true);                         // start asap

#else
    spi_set_format(lcd->spiport, 16, SPI_CPOL_1, SPI_CPOL_1, SPI_MSB_FIRST);
    for (int i = 0; i < lcd->width * lcd->height; i++)
        spi_write16_blocking(lcd->spiport, &color, 1);
    ST7735_DeSelect(lcd);
#endif
}

void LCD_WritePixel(ST7735_t *lcd, int x, int y, uint16_t col)
{
    ST7735_Select(lcd);
    ST7735_setAddrWindow(lcd, x, y, 1, 1); // Clipped area
    ST7735_RegData(lcd);
    spi_set_format(lcd->spiport, 16, SPI_CPOL_1, SPI_CPOL_1, SPI_MSB_FIRST);
    spi_write16_blocking(lcd->spiport, &col, 1);
    ST7735_DeSelect(lcd);
}