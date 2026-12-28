// SPDX-FileCopyrightText: 2026 Lars Greiss / LG Aquatic Life
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once
// Current readings as JSON, host-tested (tests/host/test_temperature.cpp, test_probe.cpp). Each
// function adds one object to the open one; a value that is not known is null.

#include "lgal/json.h"
#include "meter/probe.h"
#include "meter/temperature.h"

namespace meter {

// "temperature":{"state":"ok","celsius":25.43,"ohms":1099.0}
void write_temperature(lgal::Json& j, const temperature::Status& s);
// "probe":{"state":"ok","kind":"ph","ph":8.213,…}, for conductivity "us_cm" and "psu" instead of
// "ph"; until an EZO is found only state and kind (null)
void write_probe(lgal::Json& j, const probe::Status& s);

}  // namespace meter
