// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// The display of the meter (docs/technical.md 7.6): the display of the core (lgal/display/display.h) with the
// pictures of screens.h, filled by feed.h.

#include "esp_err.h"

namespace meter::display {

esp_err_t start();  // not without the supply of the board: the display is on its 3.3 V rail

}  // namespace meter::display
