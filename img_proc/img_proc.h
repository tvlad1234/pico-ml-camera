#ifndef _IMG_PROC_H
#define _IMG_PROC_H

void crop_frame(const uint16_t *frame, int width, int height, uint16_t *crop, int crop_x, int crop_y, int crop_w, int crop_h);
void posterize(uint16_t *img, uint16_t w, uint16_t h, uint8_t ammount);
void downsample_invert_square(const uint16_t *disp_buf, int in_size, uint16_t *mnist_img, int out_size);

#endif