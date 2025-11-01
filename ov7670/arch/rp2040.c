#include "ov7670.h"
#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "hardware/dma.h"
#include "hardware/pio.h"
#include "hardware/clocks.h"

#include "camera_frame.pio.h"

volatile OV7670_host *irq_ctxs[2];
volatile bool frame_ready = false;

void OV7670_get_frame_blocking(OV7670_host *host, void *buf, uint16_t cols, uint16_t lines)
{
    host->arch->cb = 0;

    PIO pio = host->arch->pio;
    uint sm = host->arch->sm;
    uint dma_chan = host->arch->dma_channel;

    size_t total_bytes = (size_t)lines * (2 * cols);

    pio_interrupt_clear(pio, 0);

    pio_sm_put_blocking(pio, sm, lines - 1);
    pio_sm_put_blocking(pio, sm, (2 * cols) - 1);

    dma_channel_config c = dma_channel_get_default_config(dma_chan);
    channel_config_set_read_increment(&c, false);
    channel_config_set_write_increment(&c, true);
    channel_config_set_dreq(&c, pio_get_dreq(pio, sm, false));
    channel_config_set_transfer_data_size(&c, DMA_SIZE_8);

    dma_channel_configure(
        dma_chan,
        &c,
        buf,           // destination buffer
        &pio->rxf[sm], // source: PIO RX FIFO
        total_bytes,   // number of bytes
        false          // do not start yet
    );

    pio_sm_set_enabled(pio, sm, true);

    dma_channel_start(dma_chan);

    while (!frame_ready)
        tight_loop_contents();
    frame_ready = false;

    dma_channel_wait_for_finish_blocking(dma_chan);
}

void OV7670_get_frame_with_callback(OV7670_host *host, void *buf, uint16_t cols, uint16_t lines, void (*cb)(void *))
{
    host->arch->cb = cb;

    PIO pio = host->arch->pio;
    uint sm = host->arch->sm;
    uint dma_chan = host->arch->dma_channel;

    size_t total_bytes = (size_t)lines * (2 * cols);

    pio_interrupt_clear(pio, 0);

    pio_sm_put_blocking(pio, sm, lines - 1);
    pio_sm_put_blocking(pio, sm, (2 * cols) - 1);

    dma_channel_config c = dma_channel_get_default_config(dma_chan);
    channel_config_set_read_increment(&c, false);
    channel_config_set_write_increment(&c, true);
    channel_config_set_dreq(&c, pio_get_dreq(pio, sm, false));
    channel_config_set_transfer_data_size(&c, DMA_SIZE_8);

    dma_channel_configure(
        dma_chan,
        &c,
        buf,           // destination buffer
        &pio->rxf[sm], // source: PIO RX FIFO
        total_bytes,   // number of bytes
        false          // do not start yet
    );

    pio_sm_set_enabled(pio, sm, true);

    dma_channel_start(dma_chan);
}

static void camera_isr_pio0(void)
{
    OV7670_host *camera = irq_ctxs[0];
    if (camera->arch->cb != 0)
        (camera->arch->cb)((void *)camera);
    pio_interrupt_clear(pio0, 0);
    frame_ready = true;
}

static void camera_isr_pio1(void)
{
    OV7670_host *camera = irq_ctxs[1];
    if (camera->arch->cb != 0)
        (camera->arch->cb)((void *)camera);
    pio_interrupt_clear(pio1, 0);
}

OV7670_status OV7670_arch_begin(OV7670_host *host)
{
    // SCCB
    i2c_inst_t *port = (i2c_inst_t *)host->platform;
    i2c_init(port, 400 * 1000);
    gpio_set_function(host->pins->sda, GPIO_FUNC_I2C);
    gpio_set_function(host->pins->scl, GPIO_FUNC_I2C);
    gpio_pull_up(host->pins->sda);
    gpio_pull_up(host->pins->scl);

    // Camera XCLK
    clock_gpio_init(host->pins->xclk, CLOCKS_CLK_GPOUT0_CTRL_AUXSRC_VALUE_CLK_SYS, 125000000.0 / OV7670_XCLK_HZ / 2.0f);
    sleep_ms(200);

    // DMA channel
    int dmachan = dma_claim_unused_channel(false);
    if (dmachan == -1)
        return OV7670_STATUS_ERR_PERIPHERAL;
    host->arch->dma_channel = dmachan;

    // PIO check
    if (host->arch->pio != pio0 && host->arch->pio != pio1)
        return OV7670_STATUS_ERR_PERIPHERAL;

    // PIO state machine
    int sm = pio_claim_unused_sm(host->arch->pio, false);
    printf("claimed sm %d \n\r", sm);
    if (sm == -1)
        return OV7670_STATUS_ERR_PERIPHERAL;
    host->arch->sm = sm;

    // PIO Interrupt handler
    if (host->arch->pio == pio0)
    {
        irq_ctxs[0] = host;
        irq_set_exclusive_handler(PIO0_IRQ_0, camera_isr_pio0);
        irq_set_enabled(PIO0_IRQ_0, true);
    }
    else if (host->arch->pio == pio1)
    {
        irq_ctxs[1] = host;
        irq_set_exclusive_handler(PIO1_IRQ_0, camera_isr_pio1);
        irq_set_enabled(PIO1_IRQ_0, true);
    }

    pio_interrupt_clear(host->arch->pio, 0);
    pio_set_irq0_source_enabled(host->arch->pio, pis_interrupt0, true);

    // PIO program
    uint pio_prg_offset = pio_add_program(host->arch->pio, &camera_frame_program);
    camera_frame_program_init(host->arch->pio, sm, pio_prg_offset, host->pins->camera_base);

    // Enable SM
    pio_sm_set_enabled(host->arch->pio, sm, true);

    return OV7670_STATUS_OK;
}

void OV7670_print(char *str)
{
    printf("%s\n\r", str);
}

int OV7670_read_register(void *platform, uint8_t reg)
{
    i2c_inst_t *port = (i2c_inst_t *)platform;
    uint8_t value;

    i2c_write_blocking(port, OV7670_ADDR, &reg, 1, false);
    i2c_read_blocking(port, OV7670_ADDR, &value, 1, false);

    return value;
}

void OV7670_write_register(void *platform, uint8_t reg, uint8_t value)
{
    i2c_inst_t *port = (i2c_inst_t *)platform;
    uint8_t cmdbuf[2];
    cmdbuf[0] = reg;
    cmdbuf[1] = value;

    i2c_write_blocking(port, OV7670_ADDR, cmdbuf, 2, false);
}
