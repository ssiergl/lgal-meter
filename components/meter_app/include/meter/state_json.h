// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// Current readings as JSON, host-tested (tests/host/test_temperature.cpp).

#include "lgal/json.h"
#include "meter/temperature.h"

namespace meter {

// "temperature":{"state":"ok","celsius":25.43,"ohms":1099.0} in the open object; a value that is
// not known is null
void write_temperature(lgal::Json& j, const temperature::Status& s);

}  // namespace meter
