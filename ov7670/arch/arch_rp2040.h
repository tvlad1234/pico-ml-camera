#ifndef _ARCH_RP2040_H
#define _ARCH_RP2040_H

#include <stdbool.h>
#include <stdint.h>

#include "pico/stdlib.h"
#include "hardware/dma.h"
#include "hardware/gpio.h"
#include "hardware/pio.h"
#include "hardware/pwm.h"

typedef int8_t OV7670_pin;

#define OV7670_delay_ms(x) sleep_ms(x)
#define OV7670_pin_output(pin)       \
    {                                \
        gpio_init(pin);              \
        gpio_set_dir(pin, GPIO_OUT); \
    }
#define OV7670_pin_write(pin, hi) gpio_put(pin, hi)

// OV7670 datasheet claims 10-48 MHz clock input, with 24 MHz typical.
// 24(ish) MHz is OK if camera connection is super clean. If any trouble,
// try dialing this down to 16 or 12 MHz. Even 8 MHz is OK if that's what's
// available. OV7670 has internal PLL and can step up from lower frequencies
// (to a point) if needed.
#define OV7670_XCLK_HZ 20000000 ///< XCLK to camera, 8-24 MHz

// Device-specific structure attached to the OV7670_host.arch pointer.
typedef struct
{
    PIO pio;                       ///< PIO peripheral (derived from pins)
    uint8_t sm;                    ///< State machine #
    int dma_channel;               ///< DMA channel #
    dma_channel_config dma_config; ///< DMA configuration
    uint32_t pclk_mask;            ///< GPIO bitmask for PCLK pin
    uint32_t vsync_mask;           ///< GPIO bitmask for VSYNC pin
    uint32_t hsync_mask;           ///< GPIO bitmask for HSYNC pin

    void (*cb)(void *); // callback function pointer
} OV7670_arch;

extern void OV7670_capture(uint16_t *dest, uint16_t width, uint16_t height,
                           volatile uint32_t *vsync_reg, uint32_t vsync_bit,
                           volatile uint32_t *hsync_reg, uint32_t hsync_bit);

#endif