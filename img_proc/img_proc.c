#include <stdint.h>
#include "img_proc.h"

// Image processing functions

void crop_frame(const uint16_t *frame, int width, int height, uint16_t *crop, int crop_x, int crop_y, int crop_w, int crop_h)
{
    if (crop_x < 0)
        crop_x = 0;
    if (crop_y < 0)
        crop_y = 0;
    if (crop_x + crop_w > width)
        crop_w = width - crop_x;
    if (crop_y + crop_h > height)
        crop_h = height - crop_y;

    for (int j = 0; j < crop_h; j++)
        for (int i = 0; i < crop_w; i++)
        {
            int src_idx = (crop_y + j) * width + (crop_x + i);
            int dst_idx = j * crop_w + i;
            crop[dst_idx] = frame[src_idx];
        }
}

void posterize(uint16_t *img, uint16_t w, uint16_t h, uint8_t ammount)
{
    for (int i = 0; i < w * h; i++)
    {
        uint8_t y = img[i] & 0xFF;
        int luma = y;

        if (luma < 127)
            luma -= ammount;
        else
            luma += ammount;

        if (luma < 0)
            luma = 0;
        else if (luma > 255)
            luma = 255;

        y = luma; // 255 - luma;
        img[i] = y;
    }
}

void downsample_invert_square(const uint16_t *disp_buf, int in_size, uint16_t *mnist_img, int out_size)
{
    for (int y = 0; y < out_size; y++)
        for (int x = 0; x < out_size; x++)
        {
            int sum = 0;
            int count = 0;

            int x0 = x * in_size / out_size;
            int x1 = (x + 1) * in_size / out_size;
            int y0 = y * in_size / out_size;
            int y1 = (y + 1) * in_size / out_size;

            for (int j = y0; j < y1; j++)
            {
                for (int i = x0; i < x1; i++)
                {
                    uint8_t yval = disp_buf[j * in_size + i] & 0xFF;
                    sum += 255 - yval; // invert
                    count++;
                }
            }

            mnist_img[y * out_size + x] = sum / count; // average pooling
        }
}