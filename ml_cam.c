#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "hardware/pio.h"

#include "pico/util/queue.h"
#include "pico/multicore.h"

#include "ov7670.h"
#include "st7735.h"
#include "gfx.h"

#include "img_proc.h"
#include "BitNetMCU_inference.h"
#include "BitNetMCU_model.h"

#define OV7670_SIZE_DIV4 2
#define OV7670_SIZE_DIV8 3
#define OV7670_SIZE_DIV16 4

#define CAMERA_DIV OV7670_SIZE_DIV4

#if CAMERA_DIV == OV7670_SIZE_DIV4

#define IMG_WIDTH 160
#define IMG_HEIGHT 120

#elif CAMERA_DIV == OV7670_SIZE_DIV8

#define IMG_WIDTH 80
#define IMG_HEIGHT 60

#elif CAMERA_DIV == OV7670_SIZE_DIV16

#define IMG_WIDTH 40
#define IMG_HEIGHT 30

#endif

#define CROP_SIZE IMG_HEIGHT
#define NN_IN_SIZE 16
#define MULTICORE_INFERENCE 1

#define RESULT_CANVAS_WIDTH 40
#define RESULT_CANVAS_HEIGHT 32

// Result display canvas and GFX instance
uint16_t gfx_canvas[RESULT_CANVAS_WIDTH * RESULT_CANVAS_HEIGHT];
gfx_t gfx;

// Camera hardware setup
OV7670_pins cam_pins = {
    .enable = -1,
    .reset = -1,
    .sda = 0,
    .scl = 1,
    .xclk = 21,
    .camera_base = 2,
};

OV7670_arch cam_arch = {
    .pio = pio0,
};

OV7670_host cam = {
    .arch = &cam_arch,
    .pins = &cam_pins,
    .platform = i2c0,
};

// LCD hardware setup
ST7735_t lcd = {
    .pin_cs = 17,
    .pin_dc = 20,
    .pin_rst = 16,
    .pin_sck = 18,
    .pin_tx = 19,

    .spiport = spi0,
};

// Image buffers
uint16_t buf1[IMG_HEIGHT * IMG_WIDTH];
uint16_t buf2[IMG_HEIGHT * IMG_WIDTH];

uint16_t *camera_buf = buf1;
uint16_t *disp_buf = buf2;

// Control flags
volatile uint8_t image_proc_busy = 0;
volatile uint32_t frame_no = 0;

// Camera frame rx callback
void camera_frame_cb(void *p)
{
    if (!LCD_isBusy(&lcd) && !image_proc_busy)
    {
        gpio_put(15, frame_no & 1); // timing check
        // swap buffers around
        uint16_t *swapP;
        swapP = camera_buf;
        camera_buf = disp_buf;
        disp_buf = swapP;

        // OV7670_Y2RGB565(disp_buf, IMG_HEIGHT*IMG_WIDTH);
        // LCD_WriteBitmap(0, 0, IMG_WIDTH, IMG_HEIGHT, disp_buf);
        frame_no++;
        // gpio_put(15, false); // timing check
    }
    OV7670_get_frame_with_callback(&cam, camera_buf, IMG_WIDTH, IMG_HEIGHT, camera_frame_cb);
}

// ML inference
#ifndef MULTICORE_INFERENCE
// Single core

#ifdef MODEL_CNNMNIST

uint32_t BitMnistInference(int8_t *input)
{
    int32_t layer_out[MAX_N_ACTIVATIONS];
    int8_t layer_in[MAX_N_ACTIVATIONS * 4];

    // Depthwise separable convolution with 32 bit activations and 8 bit weights
    int32_t *tmpbuf = (int32_t *)layer_out;
    int32_t *outputptr = (int32_t *)layer_in;
    for (uint32_t channel = 0; channel < L7_out_channels; channel++)
    {

        for (uint32_t i = 0; i < 16 * 16; i++)
        {
            tmpbuf[i] = input[i];
        }
        processconv33ReLU(tmpbuf, L2_weights + 9 * channel, L2_incoming_x, 4, tmpbuf);
        processconv33ReLU(tmpbuf, L4_weights + 9 * channel, L4_incoming_x, 4, tmpbuf);
        processmaxpool22(tmpbuf, L6_incoming_x, tmpbuf);
        processconv33ReLU(tmpbuf, L7_weights + 9 * channel, L7_incoming_x, 4, tmpbuf);

        outputptr = processmaxpool22(tmpbuf, L9_incoming_x, outputptr);
    }

    // Normalization and conversion to 8-bit
    ReLUNorm((int32_t *)layer_in, layer_in, L7_out_channels * L9_outgoing_x * L9_outgoing_y);

    // Fully connected layers
    processfclayer(layer_in, L11_weights, L11_bitperweight, L11_incoming_weights, L11_outgoing_weights, layer_out);
    ReLUNorm(layer_out, layer_in, L11_outgoing_weights);

    processfclayer(layer_in, L13_weights, L13_bitperweight, L13_incoming_weights, L13_outgoing_weights, layer_out);
    ReLUNorm(layer_out, layer_in, L13_outgoing_weights);

    processfclayer(layer_in, L15_weights, L15_bitperweight, L15_incoming_weights, L15_outgoing_weights, layer_out);
    return ReLUNorm(layer_out, layer_in, L15_outgoing_weights);
}

#else

uint32_t BitMnistInference(int8_t *input)
{
    int32_t layer_out[MAX_N_ACTIVATIONS];
    uint8_t layer_in[MAX_N_ACTIVATIONS];

    processfclayer(input, L1_weights, L1_bitperweight, L1_incoming_weights, L1_outgoing_weights, layer_out);
    ReLUNorm(layer_out, layer_in, L1_outgoing_weights);

    processfclayer(layer_in, L2_weights, L2_bitperweight, L2_incoming_weights, L2_outgoing_weights, layer_out);
    ReLUNorm(layer_out, layer_in, L2_outgoing_weights);

    processfclayer(layer_in, L3_weights, L3_bitperweight, L3_incoming_weights, L3_outgoing_weights, layer_out);
    ReLUNorm(layer_out, layer_in, L3_outgoing_weights);

    processfclayer(layer_in, L4_weights, L4_bitperweight, L4_incoming_weights, L4_outgoing_weights, layer_out);
    return ReLUNorm(layer_out, layer_in, L4_outgoing_weights);
}
#endif

#else

// Convolutional layers on 1st and 2nd cores, in parallel
// Fully connected layers on 2nd core, pipelined

queue_t signal_queue, result_queue; // inter-core queues

#ifdef MODEL_CNNMNIST

int8_t conv_buf[MAX_N_ACTIVATIONS * 4];
int8_t *conv_buf1 = conv_buf;
int8_t *conv_buf2 = conv_buf + (MAX_N_ACTIVATIONS * 2);

void conv_core(int core_id, int start_channel, int end_channel, int8_t *input, int32_t *outputptr)
{
    int32_t tmpbuf[16 * 16];

    for (uint32_t channel = start_channel; channel < end_channel; channel++)
    {
        for (uint32_t i = 0; i < 16 * 16; i++)
            tmpbuf[i] = input[i];

        processconv33ReLU(tmpbuf, L2_weights + 9 * channel, L2_incoming_x, 4, tmpbuf);
        processconv33ReLU(tmpbuf, L4_weights + 9 * channel, L4_incoming_x, 4, tmpbuf);
        processmaxpool22(tmpbuf, L6_incoming_x, tmpbuf);
        processconv33ReLU(tmpbuf, L7_weights + 9 * channel, L7_incoming_x, 4, tmpbuf);

        outputptr = processmaxpool22(tmpbuf, L9_incoming_x, outputptr);
    }
}

uint32_t BitMnistInference(int8_t *input)
{
    int8_t *layer_in = conv_buf;

    // get previous result from 2nd core
    uint32_t res;
    queue_remove_blocking(&result_queue, &res);

    // signal 2nd to start convolution
    queue_add_blocking(&signal_queue, &input);

    // run convolution for the first half of the channels
    conv_core(0, 0, L7_out_channels / 2, input, (int32_t *)conv_buf1);

    // wait for 2nd core to finish convolution
    queue_remove_blocking(&result_queue, &res);

    // return previous result
    return res;
}

void core1_entry()
{
    uint8_t predicted_label = 0;
    uint8_t *input_ptr;

    int32_t layer_out[MAX_N_ACTIVATIONS];
    int8_t *layer_in = conv_buf;

    while (true)
    {
        // send previous result
        queue_add_blocking(&result_queue, &predicted_label);

        // get convolution input pointer
        queue_remove_blocking(&signal_queue, &input_ptr);

        // run convolution
        conv_core(1, L7_out_channels / 2, L7_out_channels, input_ptr, (int32_t *)conv_buf2);

        // signal convolution done
        queue_add_blocking(&result_queue, &predicted_label);

        // Normalization and conversion to 8-bit
        ReLUNorm((int32_t *)layer_in, layer_in, L7_out_channels * L9_outgoing_x * L9_outgoing_y);

        // Fully connected layers
        processfclayer(layer_in, L11_weights, L11_bitperweight, L11_incoming_weights, L11_outgoing_weights, layer_out);
        ReLUNorm(layer_out, layer_in, L11_outgoing_weights);

        processfclayer(layer_in, L13_weights, L13_bitperweight, L13_incoming_weights, L13_outgoing_weights, layer_out);
        ReLUNorm(layer_out, layer_in, L13_outgoing_weights);

        processfclayer(layer_in, L15_weights, L15_bitperweight, L15_incoming_weights, L15_outgoing_weights, layer_out);

        predicted_label = ReLUNorm(layer_out, layer_in, L15_outgoing_weights);
    }
}

#else

uint32_t BitMnistInference(int8_t *input)
{
    int32_t layer_out[MAX_N_ACTIVATIONS];
    static uint8_t layer_in[MAX_N_ACTIVATIONS]; // is this legal? has to be static as 2nd core copies from here
                                                // and we don't want the compiler to optimize it away before
                                                // we receive ACK from 2nd core

    processfclayer(input, L1_weights, L1_bitperweight, L1_incoming_weights, L1_outgoing_weights, layer_out);
    ReLUNorm(layer_out, layer_in, L1_outgoing_weights);

    // signal 2nd core that we have data by sending pointer towards L3 input
    uint8_t *addr = layer_in;
    queue_add_blocking(&signal_queue, &addr);

    // wait for ack by waiting for previous result
    uint8_t res;
    queue_remove_blocking(&result_queue, &res);
    return res;
}

uint32_t BitMnistInference_second_half(int8_t *layer_in)
{
    int32_t layer_out[MAX_N_ACTIVATIONS];

    processfclayer(layer_in, L2_weights, L2_bitperweight, L2_incoming_weights, L2_outgoing_weights, layer_out);
    ReLUNorm(layer_out, layer_in, L2_outgoing_weights);

    processfclayer(layer_in, L3_weights, L3_bitperweight, L3_incoming_weights, L3_outgoing_weights, layer_out);
    ReLUNorm(layer_out, layer_in, L3_outgoing_weights);

    processfclayer(layer_in, L4_weights, L4_bitperweight, L4_incoming_weights, L4_outgoing_weights, layer_out);
    return ReLUNorm(layer_out, layer_in, L4_outgoing_weights);
}

#endif

#endif

int main()
{
    stdio_init_all();

#ifdef MULTICORE_INFERENCE
    // Initialize inter-core queues
    queue_init(&signal_queue, sizeof(uint8_t *), 32);
    queue_init(&result_queue, sizeof(uint8_t), 32);

    // Second core bringup
    multicore_reset_core1();
    multicore_fifo_drain();
    multicore_launch_core1(core1_entry);
#endif

    gpio_init(15);
    gpio_set_dir(15, true);

    OV7670_status st = OV7670_begin(&cam, OV7670_COLOR_YUV, CAMERA_DIV, 30);
    if (st != OV7670_STATUS_OK)
        panic("Eror initializing camera: %d\n\r", st);
    else
        printf("Camera init ok\n\r");

    LCD_initDisplay(&lcd, INITR_BLACKTAB);
    LCD_setRotation(&lcd, 1);
    LCD_clear(&lcd);
    LCD_wait_ready(&lcd);

    gfx_init(&gfx, gfx_canvas, RESULT_CANVAS_WIDTH, RESULT_CANVAS_HEIGHT);
    gfx_set_text_size(&gfx, 2);

    // OV7670_test_pattern(cam.platform, OV7670_TEST_PATTERN_COLOR_BAR);

    // start capturing frames
    OV7670_get_frame_with_callback(&cam, camera_buf, IMG_WIDTH, IMG_HEIGHT, camera_frame_cb);

    uint32_t prev_frame_no = frame_no;
    uint8_t predicted_label; // inference result

    while (true)
    {
        if (frame_no != prev_frame_no)
        {
            // display previous inference result
            gfx_clear(&gfx);
            gfx_printf(&gfx, " %d", predicted_label);
            LCD_WriteBitmap(&lcd, IMG_HEIGHT, 0, gfx.width, gfx.height, gfx.canvas);

            image_proc_busy = true;

            // crop square
            crop_frame(disp_buf, IMG_WIDTH, IMG_HEIGHT, disp_buf, 0, 0, CROP_SIZE, CROP_SIZE);

            // posterize
            posterize(disp_buf, CROP_SIZE, CROP_SIZE, 10);

            // downsample and invert
            uint16_t mnist_img[NN_IN_SIZE * NN_IN_SIZE];
            downsample_invert_square(disp_buf, CROP_SIZE, mnist_img, NN_IN_SIZE);

            // show model input on LCD
            uint16_t input_monitor[NN_IN_SIZE * NN_IN_SIZE];
            for (int i = 0; i < NN_IN_SIZE * NN_IN_SIZE; i++)
                input_monitor[i] = mnist_img[i];
            OV7670_Y2RGB565(input_monitor, NN_IN_SIZE * NN_IN_SIZE);
            LCD_WriteBitmap(&lcd, 132, 64, NN_IN_SIZE, NN_IN_SIZE, input_monitor);

            // convert to int8_t input format
            int8_t nn_input[NN_IN_SIZE * NN_IN_SIZE];
            for (int i = 0; i < NN_IN_SIZE * NN_IN_SIZE; i++)
                nn_input[i] = mnist_img[i] - 128;

            // convert to RGB565 for LCD
            OV7670_Y2RGB565(disp_buf, CROP_SIZE * CROP_SIZE);

            // show image on LCD
            if (!LCD_isBusy(&lcd))
                LCD_WriteBitmap(&lcd, 0, 0, CROP_SIZE, CROP_SIZE, disp_buf);

            // run inference
            // gpio_put(15, true); // timing check
            predicted_label = BitMnistInference(nn_input);
            // gpio_put(15, false); // timing check

            image_proc_busy = false;
            prev_frame_no = frame_no;
        }
    }
}
