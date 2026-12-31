// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// The adjustment of adjust_core.h, kept in flash (NVS). The task of the temperature follows a change at once.

#include "esp_err.h"
#include "meter/adjust_core.h"

namespace meter::adjust {

void init();       // loads it
Adjustment get();  // any task
esp_err_t set(const Adjustment& a);

}  // namespace meter::adjust
