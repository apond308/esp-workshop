// SPDX-License-Identifier: MIT
// Compile-time build variant (see Kconfig.projbuild and CMakePresets.json).
#pragma once

#include "sdkconfig.h"

#if CONFIG_SUPPLY_BOARD_ROTOPD_PRO
#error "RotoPD Pro firmware is coming soon. The enclosure is ready in hardware/rotopd; build a picopd preset for now."
#endif

#if CONFIG_SUPPLY_ENCODER
#error "Rotary encoder support is coming soon. Build a preset without '-encoder' for now."
#endif

#define VARIANT_BOARD_NAME CONFIG_SUPPLY_NAME " Pro"
#define VARIANT_HAS_OLED CONFIG_SUPPLY_OLED
#define VARIANT_HAS_ENCODER CONFIG_SUPPLY_ENCODER

// Text shown in the boot log and /api/status, e.g. "PicoPD Pro + OLED".
#if CONFIG_SUPPLY_OLED
#define VARIANT_NAME VARIANT_BOARD_NAME " + OLED"
#else
#define VARIANT_NAME VARIANT_BOARD_NAME
#endif
