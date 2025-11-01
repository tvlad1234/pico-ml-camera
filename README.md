# pico-ml-camera
TinyML using RP2040 and an OV7670 camera

## Project descrption
This project demonstrates real-time handwritten digit classification running on an RP2040 microcontroller, using images captured by an OV7670 camera.

Inference is done using a fully-connected [BitNetMCU](https://github.com/cpldcpu/BitNetMCU) neural network, trained on the MNIST dataset.

## Acknowledgements 

 + Machine learning and inference framework:
    + [BitNetMCU](https://github.com/cpldcpu/BitNetMCU) by [cpldcpu](https://github.com/cpldcpu)

 + OV7670 camera driver
    + [Adafruit_OV7670](https://github.com/adafruit/Adafruit_OV7670) was used to configure the camera over its I2C SCCB interface
    + The PIO program from [camera-pico-ov7670](https://github.com/usedbytes/camera-pico-ov7670), by [Brian Starkey](https://github.com/usedbytes) was used as inspiration for the PIO program used in this project. Their project interfaces the camera through a parallel-serial shift register, while this project makes direct use of the camera's parallel output.

+ ST7735 LCD driver and graphics library
    + heavily based on [Adafruit-ST7735-Library](https://github.com/adafruit/Adafruit-ST7735-Library) and [Adafruit-GFX-Library](https://github.com/adafruit/Adafruit-GFX-Library)
     