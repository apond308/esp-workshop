cmake_minimum_required(VERSION 3.13)
set(PICO_BOARD pico)  # PicoPD Pro: RP2040, 12 MHz crystal, 2 MB W25Q16 flash, same as a Pico
include(pico_sdk_import.cmake)
project(rp2040_sleep C CXX ASM)
pico_sdk_init()
add_executable(rp2040_sleep main.c)
# No pico_stdlib: its default stdio UART would drive GP0 (the shared I2C SDA line).
target_link_libraries(rp2040_sleep pico_runtime hardware_clocks hardware_gpio hardware_pll hardware_xosc)
pico_enable_stdio_uart(rp2040_sleep 0)
pico_enable_stdio_usb(rp2040_sleep 0)
