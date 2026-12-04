// SPDX-License-Identifier: MIT
// rp2040-sleep: parks the PicoPD Pro's RP2040 at minimum power so the ESP32 can own the AP33772S.
//
// 1. Every GPIO goes high-impedance: no function, output off, input buffer off, pulls off.
//    (The RP2040's reset default is "input with pull-down", which would load the shared I2C bus on GP0/GP1.)
// 2. Clocks drop to the 12 MHz crystal, the PLLs stop, then the crystal itself goes DORMANT with no wake
//    source configured, so the chip sleeps until it loses power. Reflash any time: hold BOOT while plugging in.
#include "hardware/clocks.h"
#include "hardware/gpio.h"
#include "hardware/pll.h"
#include "hardware/structs/padsbank0.h"
#include "hardware/xosc.h"

int main(void)
{
    for (uint pin = 0; pin < NUM_BANK0_GPIOS; pin++) {
        gpio_set_function(pin, GPIO_FUNC_NULL);
        gpio_set_pulls(pin, false, false);
        gpio_set_input_enabled(pin, false);
    }

    clock_configure_undivided(clk_ref, CLOCKS_CLK_REF_CTRL_SRC_VALUE_XOSC_CLKSRC, 0, XOSC_HZ);
    clock_configure_undivided(clk_sys, CLOCKS_CLK_SYS_CTRL_SRC_VALUE_CLK_REF, 0, XOSC_HZ);
    clock_stop(clk_usb);
    clock_stop(clk_adc);
    clock_stop(clk_rtc);
    clock_stop(clk_peri);
    pll_deinit(pll_sys);
    pll_deinit(pll_usb);

    xosc_dormant();  // no dormant-wake GPIO is enabled, so this never returns

    while (true) {
        __asm volatile("wfi");
    }
}
