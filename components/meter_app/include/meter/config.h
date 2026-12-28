// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// The settings of config_core.h, kept in flash (NVS). The measuring tasks follow a change at once.

#include "esp_err.h"
#include "meter/config_core.h"

namespace meter::config {

void init();   // loads them; without stored ones the defaults hold
Config get();  // any task
esp_err_t set(const Config& c);

}  // namespace meter::config
