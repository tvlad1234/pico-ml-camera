# Generated Cmake Pico project file

cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Initialise pico_sdk from installed location
# (note this can come from environment, CMake cache etc)

# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.2.0)
set(toolchainVersion 14_2_Rel1)
set(picotoolVersion 2.2.0-a4)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================
set(PICO_BOARD pico CACHE STRING "Board type")

# Pull in Raspberry Pi Pico SDK (must be before project)
include(pico_sdk_import.cmake)

project(ml_cam C CXX ASM)

# Initialise the Raspberry Pi Pico SDK
pico_sdk_init()

# Add executable. Default name is the project name, version 0.1

add_executable(ml_cam ml_cam.c ov7670/ov7670.c ov7670/arch/rp2040.c img_proc/img_proc.c st7735/st7735.c gfx/gfx.c BitNetMCU/BitNetMCU_inference.c)

pico_set_program_name(ml_cam "ml_cam")
pico_set_program_version(ml_cam "0.1")

# Generate PIO header
pico_generate_pio_header(ml_cam ${CMAKE_CURRENT_LIST_DIR}/ov7670/camera_frame.pio)

# Modify the below lines to enable/disable output over UART/USB
pico_enable_stdio_uart(ml_cam 0)
pico_enable_stdio_usb(ml_cam 0)

# Add the standard library to the build
target_link_libraries(ml_cam
        pico_stdlib)

# Add the standard include files to the build
target_include_directories(ml_cam PRIVATE
        ${CMAKE_CURRENT_LIST_DIR}
        ${CMAKE_CURRENT_LIST_DIR}/ov7670
        ${CMAKE_CURRENT_LIST_DIR}/img_proc
        ${CMAKE_CURRENT_LIST_DIR}/st7735
        ${CMAKE_CURRENT_LIST_DIR}/gfx
        ${CMAKE_CURRENT_LIST_DIR}/BitNetMCU
)

# Add any user requested libraries
target_link_libraries(ml_cam 
        hardware_i2c
        hardware_dma
        hardware_pio
        hardware_pwm
        pico_multicore
        hardware_spi
        )

pico_enable_stdio_usb(ml_cam 1)
pico_add_extra_outputs(ml_cam)

